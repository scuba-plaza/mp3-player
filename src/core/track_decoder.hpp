#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "core/id3.hpp"
#include "core/mp3_frame.hpp"
#include "core/resampler.hpp"
#include "platform/mp3_decoder.hpp"
#include "platform/music_files.hpp"

namespace core {

class TrackDecoder {
public:
    static constexpr std::size_t window_size = 4096;
    static constexpr std::uint32_t first_frame_search = 65536;
    static constexpr int dropped_after_seek = 2;

    explicit TrackDecoder(platform::Mp3Decoder& decoder)
        : decoder_{decoder}
    {
    }

    bool open(platform::MusicFile& file, std::uint32_t length_ms, std::uint32_t from_ms)
    {
        file_ = &file;
        window_at_ = 0;
        window_filled_ = 0;
        end_ = file.size();
        std::uint32_t start = 0;
        while (const std::optional<std::uint32_t> tag = id3v2_size(view(start, id3v2_header_size))) {
            if (*tag >= end_ - start) {
                return false;
            }
            start += *tag;
        }
        if (end_ - start >= id3v1_size && is_id3v1(view(end_ - static_cast<std::uint32_t>(id3v1_size), 3))) {
            end_ -= static_cast<std::uint32_t>(id3v1_size);
        }
        stream_.reset();
        const std::optional<std::uint32_t> first = find(start, first_frame_search);
        if (!first) {
            return false;
        }
        stream_ = header_at(*first);
        const std::optional<XingTable> table = parse_xing(view(*first, stream_->size), *stream_);
        std::uint32_t audio_from = *first;
        std::uint32_t duration_ms = length_ms;
        if (table) {
            audio_from += stream_->size;
            if (table->frames.value_or(0) > 0) {
                duration_ms = xing_duration_ms(*table, *stream_);
            }
        }
        const bool past_the_end = duration_ms > 0 && from_ms >= duration_ms;
        position_ = past_the_end ? end_ : seek_offset({*first, audio_from, end_}, table, from_ms, duration_ms);
        synced_ = position_ == audio_from;
        to_drop_ = from_ms > 0 ? dropped_after_seek : 0;
        held_ = 0;
        resampler_.reset();
        return true;
    }

    [[nodiscard]] std::optional<std::span<const std::int16_t>> next()
    {
        if (position_ + frame_header_size > end_) {
            return std::nullopt;
        }
        output_.clear();
        std::optional<FrameHeader> header = synced_ ? header_at(position_) : confirmed(position_);
        if (header && !same_stream(*header, *stream_)) {
            header.reset();
        }
        if (header && position_ + header->size > end_) {
            return std::nullopt;
        }
        if (!header) {
            resync();
            return output_;
        }
        const std::span<const std::uint8_t> frame = view(position_, header->size);
        if (frame.size() < header->size) {
            return std::nullopt;
        }
        const MainData data = main_data(frame, *header);
        const bool starved = data.reaches_back > held_;
        held_ = std::min(held_ + data.carries, longest_reach_back);
        const std::optional<platform::DecodedFrame> decoded = decoder_.decode(frame, pcm_);
        position_ += header->size;
        synced_ = true;
        if (!decoded) {
            return output_;
        }
        if (to_drop_ > 0) {
            --to_drop_;
            return output_;
        }
        if (starved) {
            return output_;
        }
        resampler_.process(std::span{pcm_}.first(std::min(decoded->samples, pcm_.size())), decoded->sample_rate, decoded->channels, output_);
        return output_;
    }

private:
    [[nodiscard]] std::span<const std::uint8_t> view(std::uint32_t offset, std::size_t count)
    {
        if (offset >= end_) {
            return {};
        }
        count = std::min<std::size_t>(count, end_ - offset);
        if (offset < window_at_ || offset + count > window_at_ + window_filled_) {
            window_at_ = offset;
            window_filled_ = file_->read(offset, std::span{window_}.first(std::min<std::size_t>(window_.size(), end_ - offset)));
            if (window_filled_ == 0) {
                end_ = offset;
                return {};
            }
        }
        const std::size_t skip = offset - window_at_;
        return std::span<const std::uint8_t>{window_}.subspan(skip, std::min(count, window_filled_ - skip));
    }

    [[nodiscard]] std::optional<FrameHeader> header_at(std::uint32_t offset)
    {
        return parse_frame_header(view(offset, frame_header_size));
    }

    [[nodiscard]] std::optional<FrameHeader> confirmed(std::uint32_t offset)
    {
        const std::optional<FrameHeader> header = header_at(offset);
        if (!header || offset + header->size > end_) {
            return std::nullopt;
        }
        const std::uint32_t following = offset + header->size;
        if (following + frame_header_size > end_) {
            return header;
        }
        const std::optional<FrameHeader> next_header = header_at(following);
        if (!next_header || !same_stream(*header, *next_header)) {
            return std::nullopt;
        }
        return header;
    }

    [[nodiscard]] std::optional<std::uint32_t> find(std::uint32_t from, std::uint32_t span)
    {
        for (std::uint32_t at = from; at - from < span && at + frame_header_size <= end_; ++at) {
            const std::span<const std::uint8_t> bytes = view(at, 1);
            if (bytes.empty() || bytes[0] != 0xFF) {
                continue;
            }
            const std::optional<FrameHeader> header = confirmed(at);
            if (header && (!stream_ || same_stream(*header, *stream_))) {
                return at;
            }
        }
        return std::nullopt;
    }

    void resync()
    {
        synced_ = false;
        const std::uint32_t from = position_ + 1;
        if (const std::optional<std::uint32_t> found = find(from, window_size)) {
            position_ = *found;
            return;
        }
        position_ = static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t{from} + window_size, end_));
    }

    platform::Mp3Decoder& decoder_;
    platform::MusicFile* file_ = nullptr;
    std::vector<std::uint8_t> window_ = std::vector<std::uint8_t>(window_size);
    std::uint32_t window_at_ = 0;
    std::size_t window_filled_ = 0;
    std::uint32_t position_ = 0;
    std::uint32_t end_ = 0;
    std::optional<FrameHeader> stream_;
    bool synced_ = false;
    int to_drop_ = 0;
    std::uint32_t held_ = 0;
    std::array<std::int16_t, platform::largest_decoded_frame> pcm_{};
    Resampler resampler_;
    std::vector<std::int16_t> output_;
};

}
