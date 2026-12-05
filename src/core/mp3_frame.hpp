#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace core {

inline constexpr std::size_t frame_header_size = 4;
inline constexpr std::size_t largest_frame = 1441;

struct FrameHeader {
    std::uint8_t version;
    std::uint8_t channels;
    std::uint32_t bitrate;
    std::uint32_t sample_rate;
    std::uint16_t samples;
    std::uint16_t size;
};

[[nodiscard]] inline std::optional<FrameHeader> parse_frame_header(std::span<const std::uint8_t> bytes)
{
    if (bytes.size() < frame_header_size || bytes[0] != 0xFF || (bytes[1] & 0xE0U) != 0xE0U) {
        return std::nullopt;
    }
    const unsigned version_bits = (bytes[1] >> 3U) & 3U;
    const unsigned layer_bits = (bytes[1] >> 1U) & 3U;
    const unsigned bitrate_index = bytes[2] >> 4U;
    const unsigned rate_index = (bytes[2] >> 2U) & 3U;
    if (version_bits == 1 || layer_bits != 1 || bitrate_index == 0 || bitrate_index == 15 || rate_index == 3) {
        return std::nullopt;
    }
    constexpr std::array<std::uint16_t, 15> mpeg1_rates{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    constexpr std::array<std::uint16_t, 15> mpeg2_rates{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    constexpr std::array<std::uint32_t, 3> base_rates{44100, 48000, 32000};
    const bool mpeg1 = version_bits == 3;
    FrameHeader header{};
    header.version = mpeg1 ? 1 : (version_bits == 2 ? 2 : 25);
    header.channels = (bytes[3] >> 6U) == 3 ? 1 : 2;
    header.bitrate = 1000U * (mpeg1 ? mpeg1_rates[bitrate_index] : mpeg2_rates[bitrate_index]);
    header.sample_rate = base_rates[rate_index] / (mpeg1 ? 1 : (version_bits == 2 ? 2 : 4));
    header.samples = mpeg1 ? 1152 : 576;
    const std::uint32_t padding = (bytes[2] >> 1U) & 1U;
    header.size = static_cast<std::uint16_t>(header.samples / 8U * header.bitrate / header.sample_rate + padding);
    return header;
}

[[nodiscard]] inline bool same_stream(const FrameHeader& a, const FrameHeader& b)
{
    return a.version == b.version && a.sample_rate == b.sample_rate;
}

struct XingTable {
    std::optional<std::uint32_t> frames;
    std::optional<std::uint32_t> bytes;
    std::optional<std::array<std::uint8_t, 100>> toc;
};

inline constexpr std::uint32_t longest_reach_back = 511;

struct MainData {
    std::uint32_t reaches_back;
    std::uint32_t carries;
};

[[nodiscard]] inline MainData main_data(std::span<const std::uint8_t> frame, const FrameHeader& header)
{
    const bool mpeg1 = header.version == 1;
    const bool mono = header.channels == 1;
    const std::size_t checksum = (frame[1] & 1U) == 0 ? 2 : 0;
    const std::size_t at = frame_header_size + checksum;
    const std::size_t side = mpeg1 ? (mono ? 17 : 32) : (mono ? 9 : 17);
    if (frame.size() < at + side) {
        return {0, 0};
    }
    const std::uint32_t reaches_back = mpeg1 ? (std::uint32_t{frame[at]} << 1U) | (frame[at + 1] >> 7U) : frame[at];
    return {reaches_back, static_cast<std::uint32_t>(frame.size() - at - side)};
}

namespace detail {

[[nodiscard]] inline std::optional<std::uint32_t> big_endian(std::span<const std::uint8_t> data, std::size_t& at)
{
    if (at + 4 > data.size()) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        value = (value << 8U) | data[at++];
    }
    return value;
}

[[nodiscard]] inline bool xing_tag(std::span<const std::uint8_t> frame, std::size_t at)
{
    if (at + 8 > frame.size()) {
        return false;
    }
    constexpr std::array<std::uint8_t, 4> variable{'X', 'i', 'n', 'g'};
    constexpr std::array<std::uint8_t, 4> constant{'I', 'n', 'f', 'o'};
    const auto tag = frame.subspan(at, 4);
    return std::ranges::equal(tag, variable) || std::ranges::equal(tag, constant);
}

}

[[nodiscard]] inline std::optional<XingTable> parse_xing(std::span<const std::uint8_t> frame, const FrameHeader& header)
{
    const bool mono = header.channels == 1;
    const std::size_t side = header.version == 1 ? (mono ? 17 : 32) : (mono ? 9 : 17);
    std::size_t at = frame_header_size + side;
    if (!detail::xing_tag(frame, at)) {
        at += 2;
        if (!detail::xing_tag(frame, at)) {
            return std::nullopt;
        }
    }
    at += 4;
    const std::optional<std::uint32_t> flags = detail::big_endian(frame, at);
    XingTable table;
    if (*flags & 1U) {
        table.frames = detail::big_endian(frame, at);
    }
    if (*flags & 2U) {
        table.bytes = detail::big_endian(frame, at);
    }
    if ((*flags & 4U) && at + 100 <= frame.size()) {
        table.toc.emplace();
        std::ranges::copy(frame.subspan(at, 100), table.toc->begin());
    }
    return table;
}

[[nodiscard]] inline std::uint32_t xing_duration_ms(const XingTable& table, const FrameHeader& header)
{
    return static_cast<std::uint32_t>(std::uint64_t{table.frames.value_or(0)} * header.samples * 1000 / header.sample_rate);
}

struct SeekRange {
    std::uint32_t xing_at;
    std::uint32_t audio_from;
    std::uint32_t audio_to;
};

[[nodiscard]] inline std::uint32_t seek_offset(const SeekRange& range, const std::optional<XingTable>& table, std::uint32_t from_ms, std::uint32_t duration_ms)
{
    if (from_ms == 0 || duration_ms == 0) {
        return range.audio_from;
    }
    if (from_ms >= duration_ms) {
        return range.audio_to;
    }
    std::uint64_t offset = 0;
    if (table && table->toc) {
        const std::uint64_t scaled = std::uint64_t{from_ms} * 100'000 / duration_ms;
        const std::size_t percent = static_cast<std::size_t>(scaled / 1000);
        const std::int64_t low = (*table->toc)[percent];
        const std::int64_t high = percent < 99 ? (*table->toc)[percent + 1] : 256;
        constexpr std::int64_t half_a_truncated_step = 500;
        const std::uint64_t x = static_cast<std::uint64_t>(low * 1000 + (high - low) * static_cast<std::int64_t>(scaled % 1000) + half_a_truncated_step);
        const std::uint32_t total = table->bytes.value_or(range.audio_to - range.xing_at);
        offset = range.xing_at + x * total / 256'000;
    }
    else {
        offset = range.audio_from + std::uint64_t{range.audio_to - range.audio_from} * from_ms / duration_ms;
    }
    return static_cast<std::uint32_t>(std::clamp<std::uint64_t>(offset, range.audio_from, range.audio_to));
}

}
