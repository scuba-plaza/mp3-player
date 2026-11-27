#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

#include "platform/audio.hpp"
#include "platform/clock.hpp"

namespace platform {

class FakeAudio final : public Audio {
public:
    using Durations = std::function<std::uint32_t(core::TrackId)>;

    FakeAudio(const Clock& clock, Durations durations)
        : clock_{clock}
        , durations_{std::move(durations)}
    {
    }

    void load(core::TrackId track, std::uint32_t from_ms) override
    {
        track_ = track;
        base_ms_ = from_ms;
        playing_ = false;
    }

    void resume() override
    {
        if (track_ && !playing_) {
            playing_ = true;
            resumed_at_ms_ = clock_.now_ms();
        }
    }

    void pause() override
    {
        base_ms_ = position_ms();
        playing_ = false;
    }

    [[nodiscard]] std::uint32_t position_ms() const override
    {
        if (!track_) {
            return 0;
        }
        const std::uint32_t elapsed = playing_ ? clock_.now_ms() - resumed_at_ms_ : 0;
        return std::min(base_ms_ + elapsed, durations_(*track_));
    }

    [[nodiscard]] bool ended() const override
    {
        return track_ && position_ms() >= durations_(*track_);
    }

    void set_volume(std::uint8_t percent) override
    {
        volume_ = percent;
    }

    [[nodiscard]] std::optional<core::TrackId> track() const
    {
        return track_;
    }

    [[nodiscard]] bool playing() const
    {
        return playing_ && !ended();
    }

    [[nodiscard]] std::uint8_t volume() const
    {
        return volume_;
    }

private:
    const Clock& clock_;
    Durations durations_;
    std::optional<core::TrackId> track_;
    std::uint32_t base_ms_ = 0;
    std::uint32_t resumed_at_ms_ = 0;
    bool playing_ = false;
    std::uint8_t volume_ = 0;
};

}
