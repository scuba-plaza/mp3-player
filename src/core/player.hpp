#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "core/queue.hpp"
#include "core/track_id.hpp"
#include "platform/audio.hpp"
#include "platform/clock.hpp"

namespace core {

enum class PlayState : std::uint8_t {
    Stopped,
    Playing,
    Paused,
};

enum class Sleep : std::uint8_t {
    Off,
    Minutes15,
    Minutes30,
    Minutes45,
    Hour,
    EndOfSong,
};

enum class Notice : std::uint8_t {
    SleepEnded,
};

struct Session {
    QueueState queue;
    std::uint32_t position_ms = 0;
    std::uint8_t volume = 0;
};

class Player {
public:
    static constexpr std::uint32_t restart_after_ms = 3000;
    static constexpr int volume_step = 5;

    Player(platform::Audio& audio, const platform::Clock& clock)
        : audio_{audio}
        , clock_{clock}
    {
        audio_.set_volume(volume_);
    }

    void start(std::vector<TrackId> list, std::size_t index)
    {
        queue_.start(std::move(list), index);
        audio_.load(*queue_.current(), 0);
        state_ = PlayState::Paused;
        toggle();
    }

    std::optional<Notice> tick()
    {
        if (state_ != PlayState::Playing) {
            return std::nullopt;
        }
        if (sleep_ != Sleep::Off && sleep_ != Sleep::EndOfSong && clock_.now_ms() - sleep_from_ms_ >= sleep_ms()) {
            return end_sleep();
        }
        if (!audio_.ended()) {
            return std::nullopt;
        }
        const bool moved = queue_.finish();
        audio_.load(*queue_.current(), 0);
        if (sleep_ == Sleep::EndOfSong) {
            return end_sleep();
        }
        if (moved) {
            audio_.resume();
        }
        else {
            state_ = PlayState::Paused;
        }
        return std::nullopt;
    }

    void toggle()
    {
        if (state_ == PlayState::Playing) {
            audio_.pause();
            state_ = PlayState::Paused;
        }
        else if (state_ == PlayState::Paused && headphones_) {
            audio_.resume();
            state_ = PlayState::Playing;
        }
    }

    void set_headphones(bool connected)
    {
        headphones_ = connected;
        if (!connected && state_ == PlayState::Playing) {
            toggle();
        }
    }

    void set_sleep(Sleep sleep)
    {
        sleep_ = sleep;
        sleep_from_ms_ = clock_.now_ms();
    }

    [[nodiscard]] Sleep sleep() const
    {
        return sleep_;
    }

    void next()
    {
        if (state_ != PlayState::Stopped && queue_.skip()) {
            change_song();
        }
    }

    void play_from(std::size_t index)
    {
        if (index >= queue_.upcoming().size()) {
            return;
        }
        queue_.play_from(index);
        audio_.load(*queue_.current(), 0);
        state_ = PlayState::Paused;
        toggle();
    }

    void previous()
    {
        if (state_ == PlayState::Stopped) {
            return;
        }
        if (audio_.position_ms() < restart_after_ms) {
            queue_.previous();
        }
        change_song();
    }

    void seek_by(std::int32_t delta_ms)
    {
        const std::int64_t target = std::int64_t{audio_.position_ms()} + delta_ms;
        change_song(static_cast<std::uint32_t>(std::max<std::int64_t>(target, 0)));
    }

    void set_volume(std::uint8_t percent)
    {
        volume_ = std::min<std::uint8_t>(percent, 100);
        audio_.set_volume(volume_);
    }

    void step_volume(int steps)
    {
        set_volume(static_cast<std::uint8_t>(std::clamp(volume_ + steps * volume_step, 0, 100)));
    }

    void volume_from_headphones(std::uint8_t percent)
    {
        const std::uint8_t before = volume_;
        set_volume(percent);
        headphone_volume_change_ = headphone_volume_change_ || volume_ != before;
    }

    [[nodiscard]] bool take_headphone_volume_change()
    {
        return std::exchange(headphone_volume_change_, false);
    }

    [[nodiscard]] std::uint8_t volume() const
    {
        return volume_;
    }

    [[nodiscard]] Queue& queue()
    {
        return queue_;
    }

    [[nodiscard]] const Queue& queue() const
    {
        return queue_;
    }

    [[nodiscard]] Session save() const
    {
        return {queue_.state(), audio_.position_ms(), volume_};
    }

    void restore(Session session)
    {
        queue_.restore(std::move(session.queue));
        set_volume(session.volume);
        if (!queue_.current()) {
            return;
        }
        audio_.load(*queue_.current(), session.position_ms);
        state_ = PlayState::Paused;
    }

    [[nodiscard]] std::uint32_t position_ms() const
    {
        return audio_.position_ms();
    }

    [[nodiscard]] PlayState state() const
    {
        return state_;
    }

private:
    [[nodiscard]] std::uint32_t sleep_ms() const
    {
        constexpr std::uint32_t minute_ms = 60'000;
        constexpr std::array<std::uint32_t, 5> minutes{0, 15, 30, 45, 60};
        return minutes[static_cast<std::size_t>(sleep_)] * minute_ms;
    }

    Notice end_sleep()
    {
        sleep_ = Sleep::Off;
        if (state_ == PlayState::Playing) {
            toggle();
        }
        return Notice::SleepEnded;
    }

    void change_song(std::uint32_t from_ms = 0)
    {
        if (!queue_.current()) {
            return;
        }
        audio_.load(*queue_.current(), from_ms);
        if (state_ == PlayState::Playing) {
            audio_.resume();
        }
    }

    platform::Audio& audio_;
    const platform::Clock& clock_;
    Queue queue_;
    PlayState state_ = PlayState::Stopped;
    bool headphones_ = true;
    Sleep sleep_ = Sleep::Off;
    std::uint32_t sleep_from_ms_ = 0;
    std::uint8_t volume_ = 60;
    bool headphone_volume_change_ = false;
};

}
