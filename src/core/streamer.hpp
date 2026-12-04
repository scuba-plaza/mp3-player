#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "core/pcm_buffer.hpp"
#include "core/track_decoder.hpp"
#include "core/track_id.hpp"
#include "platform/audio.hpp"
#include "platform/clock.hpp"
#include "platform/mp3_decoder.hpp"
#include "platform/music_files.hpp"

namespace core {

struct TrackFile {
    std::string path;
    std::uint32_t length_ms;
};

using TrackResolver = std::function<std::optional<TrackFile>(TrackId)>;

[[nodiscard]] constexpr std::uint16_t gain_for(std::uint8_t percent)
{
    const std::uint32_t clamped = percent > 100 ? 100 : percent;
    return static_cast<std::uint16_t>((clamped * clamped * PcmBuffer::unity + 5'000) / 10'000);
}

class Streamer final : public platform::Audio {
public:
    static constexpr std::uint32_t skip_broken_after_ms = 2000;

    Streamer(platform::MusicFiles& files, platform::Mp3Decoder& decoder, const platform::Clock& clock, TrackResolver resolver, std::size_t buffer_frames)
        : files_{files}
        , clock_{clock}
        , resolver_{std::move(resolver)}
        , pcm_{buffer_frames}
        , track_{decoder}
    {
    }

    void load(TrackId track, std::uint32_t from_ms) override
    {
        const std::optional<TrackFile> found = resolver_(track);
        Request request{generation_ + 1, found ? found->path : std::string{}, found ? found->length_ms : 0, from_ms};
        ++generation_;
        loaded_ = true;
        loaded_at_ms_ = clock_.now_ms();
        pcm_.set_playing(false);
        pcm_.restart(request.generation, from_ms, request.length_ms);
        if (!found) {
            pcm_.fail(request.generation);
        }
        const std::lock_guard lock{mutex_};
        request_ = std::move(request);
    }

    void resume() override
    {
        if (loaded_) {
            pcm_.set_playing(true);
        }
    }

    void pause() override
    {
        pcm_.set_playing(false);
    }

    [[nodiscard]] std::uint32_t position_ms() const override
    {
        return loaded_ ? pcm_.position_ms() : 0;
    }

    [[nodiscard]] bool ended() const override
    {
        if (!loaded_) {
            return false;
        }
        if (pcm_.failed()) {
            return clock_.now_ms() - loaded_at_ms_ >= skip_broken_after_ms;
        }
        return pcm_.drained();
    }

    void set_volume(std::uint8_t percent) override
    {
        volume_ = percent;
        apply_gain();
    }

    void set_headphone_volume(bool theirs)
    {
        headphone_volume_ = theirs;
        apply_gain();
    }

    [[nodiscard]] PcmBuffer& pcm()
    {
        return pcm_;
    }

    bool pump()
    {
        if (std::optional<Request> request = take()) {
            start(*request);
            return true;
        }
        if (!decoding_) {
            return false;
        }
        if (pending_.empty()) {
            const std::optional<std::span<const std::int16_t>> chunk = track_.next();
            if (!chunk) {
                end_of_track();
                return true;
            }
            pending_ = *chunk;
            if (pending_.empty()) {
                return true;
            }
        }
        const std::size_t written = pcm_.write(active_.generation, pending_);
        pending_ = pending_.subspan(written);
        produced_ = produced_ || written > 0;
        return written > 0;
    }

private:
    struct Request {
        std::uint32_t generation = 0;
        std::string path;
        std::uint32_t length_ms = 0;
        std::uint32_t from_ms = 0;
    };

    [[nodiscard]] std::optional<Request> take()
    {
        const std::lock_guard lock{mutex_};
        if (request_.generation == active_.generation) {
            return std::nullopt;
        }
        return request_;
    }

    void start(const Request& request)
    {
        const bool same_file = file_ != nullptr && request.path == active_.path;
        active_ = request;
        pending_ = {};
        produced_ = false;
        decoding_ = false;
        if (request.path.empty()) {
            return;
        }
        if (!same_file) {
            file_ = files_.open(request.path);
        }
        if (!file_ || !track_.open(*file_, request.length_ms, request.from_ms)) {
            file_.reset();
            pcm_.fail(request.generation);
            return;
        }
        decoding_ = true;
    }

    void end_of_track()
    {
        decoding_ = false;
        if (!produced_ && active_.from_ms == 0) {
            file_.reset();
            pcm_.fail(active_.generation);
            return;
        }
        pcm_.finish(active_.generation);
    }

    void apply_gain()
    {
        pcm_.set_gain(headphone_volume_ ? PcmBuffer::unity : gain_for(volume_));
    }

    platform::MusicFiles& files_;
    const platform::Clock& clock_;
    TrackResolver resolver_;
    PcmBuffer pcm_;

    std::uint32_t generation_ = 0;
    std::uint32_t loaded_at_ms_ = 0;
    bool loaded_ = false;
    std::uint8_t volume_ = 0;
    bool headphone_volume_ = false;

    std::mutex mutex_;
    Request request_;

    Request active_;
    TrackDecoder track_;
    std::unique_ptr<platform::MusicFile> file_;
    std::span<const std::int16_t> pending_;
    bool decoding_ = false;
    bool produced_ = false;
};

}
