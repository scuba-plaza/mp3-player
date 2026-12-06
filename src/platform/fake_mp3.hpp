#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/mp3_frame.hpp"
#include "platform/mp3_decoder.hpp"
#include "platform/music_files.hpp"

namespace platform {

inline constexpr std::size_t fake_frame_size = 417;
inline constexpr std::size_t fake_marker_at = 40;
inline constexpr std::uint8_t fake_refused_marker = 0xEE;

inline void append_fake_frame(std::vector<std::uint8_t>& out, std::uint8_t marker)
{
    const std::size_t at = out.size();
    out.resize(at + fake_frame_size, 0);
    out[at] = 0xFF;
    out[at + 1] = 0xFB;
    out[at + 2] = 0x90;
    out[at + fake_marker_at] = marker;
}

class FakeMp3Decoder final : public Mp3Decoder {
public:
    std::optional<DecodedFrame> decode(std::span<const std::uint8_t> frame, std::span<std::int16_t> out) override
    {
        const std::optional<core::FrameHeader> header = core::parse_frame_header(frame);
        if (!header || frame.size() <= fake_marker_at || frame[fake_marker_at] == fake_refused_marker) {
            return std::nullopt;
        }
        const std::size_t samples = std::size_t{header->samples} * header->channels;
        std::ranges::fill(out.first(samples), static_cast<std::int16_t>(frame[fake_marker_at]));
        return DecodedFrame{header->sample_rate, header->channels, samples};
    }
};

class MemoryMusicFile final : public MusicFile {
public:
    explicit MemoryMusicFile(std::shared_ptr<const std::vector<std::uint8_t>> bytes)
        : bytes_{std::move(bytes)}
    {
    }

    [[nodiscard]] std::uint32_t size() const override
    {
        return static_cast<std::uint32_t>(bytes_->size());
    }

    std::size_t read(std::uint32_t offset, std::span<std::uint8_t> out) override
    {
        if (offset >= bytes_->size()) {
            return 0;
        }
        const std::size_t count = std::min(out.size(), bytes_->size() - offset);
        std::ranges::copy(std::span{*bytes_}.subspan(offset, count), out.begin());
        return count;
    }

private:
    std::shared_ptr<const std::vector<std::uint8_t>> bytes_;
};

class MemoryMusicFiles final : public MusicFiles {
public:
    void add(std::string path, std::vector<std::uint8_t> bytes)
    {
        files_[std::move(path)] = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
    }

    [[nodiscard]] std::unique_ptr<MusicFile> open(std::string_view path) override
    {
        ++opened_;
        const auto found = files_.find(std::string{path});
        if (found == files_.end()) {
            return nullptr;
        }
        return std::make_unique<MemoryMusicFile>(found->second);
    }

    [[nodiscard]] int opened() const
    {
        return opened_;
    }

private:
    std::map<std::string, std::shared_ptr<const std::vector<std::uint8_t>>> files_;
    int opened_ = 0;
};

}
