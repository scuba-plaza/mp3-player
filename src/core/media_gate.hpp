#pragma once

#include <cstdint>
#include <optional>

#include "platform/clock.hpp"
#include "platform/radio.hpp"

namespace core {

class MediaGate {
public:
    static constexpr std::uint32_t suspend_after_ms = 2'000;
    static constexpr std::uint32_t retry_after_ms = 500;
    static constexpr std::uint32_t yield_ms = 3'000;
    static constexpr std::uint32_t answer_ms = 3'000;

    MediaGate(platform::MediaControl& control, const platform::Clock& clock)
        : control_{control}
        , clock_{clock}
    {
    }

    void update(bool linked, bool playing)
    {
        if (!linked) {
            reset();
            return;
        }
        const std::uint32_t now = clock_.now_ms();
        if (waiting() && now - since_ms_ >= answer_ms) {
            back_off(retry_after_ms);
        }
        if (state_ == State::Idle) {
            if (playing && now - since_ms_ >= delay_ms_) {
                ask(platform::MediaCommand::Check, State::Checking);
            }
        }
        else if (state_ == State::Started) {
            if (playing) {
                quiet_since_ms_.reset();
            }
            else if (!quiet_since_ms_) {
                quiet_since_ms_ = now;
            }
            else if (now - *quiet_since_ms_ >= suspend_after_ms) {
                ask(platform::MediaCommand::Suspend, State::Suspending);
            }
        }
    }

    void acknowledged(platform::MediaCommand command, bool ok)
    {
        if (state_ == State::Checking && command == platform::MediaCommand::Check) {
            if (ok) {
                ask(platform::MediaCommand::Start, State::Starting);
            }
            else {
                back_off(retry_after_ms);
            }
        }
        else if (state_ == State::Starting && command == platform::MediaCommand::Start) {
            if (ok) {
                started();
            }
            else {
                back_off(retry_after_ms);
            }
        }
        else if (state_ == State::Suspending && command == platform::MediaCommand::Suspend) {
            if (ok) {
                back_off(0);
            }
            else {
                started();
            }
        }
    }

    void stream_stopped()
    {
        if (state_ == State::Started) {
            back_off(yield_ms);
        }
    }

    void reset()
    {
        state_ = State::Idle;
        delay_ms_ = 0;
        quiet_since_ms_.reset();
    }

private:
    enum class State : std::uint8_t {
        Idle,
        Checking,
        Starting,
        Started,
        Suspending,
    };

    [[nodiscard]] bool waiting() const
    {
        return state_ == State::Checking || state_ == State::Starting || state_ == State::Suspending;
    }

    void ask(platform::MediaCommand command, State next)
    {
        state_ = next;
        since_ms_ = clock_.now_ms();
        control_.send(command);
    }

    void started()
    {
        state_ = State::Started;
        quiet_since_ms_.reset();
    }

    void back_off(std::uint32_t delay_ms)
    {
        state_ = State::Idle;
        since_ms_ = clock_.now_ms();
        delay_ms_ = delay_ms;
    }

    platform::MediaControl& control_;
    const platform::Clock& clock_;
    State state_ = State::Idle;
    std::uint32_t since_ms_ = 0;
    std::uint32_t delay_ms_ = 0;
    std::optional<std::uint32_t> quiet_since_ms_;
};

}
