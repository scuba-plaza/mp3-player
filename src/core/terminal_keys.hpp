#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/key.hpp"
#include "core/protocol.hpp"

namespace core {

struct TimedEdge {
    Edge edge;
    std::uint32_t at_ms;
};

class TerminalKeys {
public:
    static constexpr std::uint32_t tap_ms = 80;
    static constexpr std::uint32_t hold_ms = 1000;
    static constexpr std::uint32_t escape_ms = 50;
    static constexpr std::uint32_t remote_timeout_ms = 1500;
    static constexpr std::uint32_t repeat_wait_ms = 700;
    static constexpr std::uint32_t repeat_gap_ms = 250;

    void feed(std::uint8_t byte, std::uint32_t now_ms)
    {
        if (byte == static_cast<std::uint8_t>(remote_start)) {
            state_ = State::Remote;
            line_.clear();
            return;
        }
        switch (state_) {
        case State::Remote:
            remote(static_cast<char>(byte), now_ms);
            return;
        case State::Escape:
            if (byte == '[') {
                state_ = State::Csi;
                params_.clear();
                return;
            }
            if (byte == 'O') {
                state_ = State::Ss3;
                params_.clear();
                return;
            }
            state_ = State::Idle;
            start(Key::Back, tap_ms, now_ms);
            plain(byte, now_ms);
            return;
        case State::Csi:
            if (byte >= 0x40 && byte <= 0x7E) {
                state_ = State::Idle;
                arrow(byte, !params_.empty(), now_ms);
            }
            else {
                params_ += static_cast<char>(byte);
            }
            return;
        case State::Ss3:
            state_ = State::Idle;
            arrow(byte, false, now_ms);
            return;
        case State::Idle:
            if (byte == 0x1B) {
                state_ = State::Escape;
                escape_at_ms_ = now_ms;
                return;
            }
            plain(byte, now_ms);
            return;
        }
    }

    [[nodiscard]] std::vector<TimedEdge> take(std::uint32_t now_ms)
    {
        if (state_ == State::Escape && now_ms - escape_at_ms_ >= escape_ms) {
            state_ = State::Idle;
            start(Key::Back, tap_ms, now_ms);
        }
        release_silent_remote(now_ms);
        settle_power(now_ms);
        std::vector<TimedEdge> due;
        std::vector<TimedEdge> later;
        for (const TimedEdge& pending : pending_) {
            if (static_cast<std::int32_t>(now_ms - pending.at_ms) >= 0) {
                due.push_back(pending);
            }
            else {
                later.push_back(pending);
            }
        }
        pending_.swap(later);
        return due;
    }

private:
    enum class State : std::uint8_t {
        Idle,
        Escape,
        Csi,
        Ss3,
        Remote,
    };

    static constexpr std::size_t longest_line = 16;

    void remote(char byte, std::uint32_t now_ms)
    {
        line_ += byte;
        if (byte == '\n') {
            state_ = State::Idle;
            remote_seen_ms_ = now_ms;
            if (trim_line_end(line_) == keep_alive_line) {
                return;
            }
            if (const std::optional<Edge> edge = parse_line(line_)) {
                remote_held_[static_cast<std::size_t>(edge->key)] = edge->down;
                pending_.push_back({*edge, now_ms});
            }
        }
        else if (line_.size() >= longest_line) {
            state_ = State::Idle;
        }
    }

    void power_byte(std::uint32_t now_ms)
    {
        settle_power(now_ms);
        if (power_held_) {
            power_last_ms_ = now_ms;
        }
        else if (power_first_ms_) {
            power_first_ms_.reset();
            power_held_ = true;
            power_last_ms_ = now_ms;
            pending_.push_back({{Key::Power, true}, now_ms});
        }
        else {
            power_first_ms_ = now_ms;
        }
    }

    void settle_power(std::uint32_t now_ms)
    {
        if (power_first_ms_ && now_ms - *power_first_ms_ >= repeat_wait_ms) {
            const std::uint32_t at_ms = *power_first_ms_ + repeat_wait_ms;
            power_first_ms_.reset();
            pending_.push_back({{Key::Power, true}, at_ms});
            pending_.push_back({{Key::Power, false}, at_ms + tap_ms});
        }
        if (power_held_ && now_ms - power_last_ms_ >= repeat_gap_ms) {
            power_held_ = false;
            pending_.push_back({{Key::Power, false}, power_last_ms_ + repeat_gap_ms});
        }
    }

    void release_silent_remote(std::uint32_t now_ms)
    {
        if (now_ms - remote_seen_ms_ < remote_timeout_ms) {
            return;
        }
        for (const Key key : all_keys) {
            bool& held = remote_held_[static_cast<std::size_t>(key)];
            if (held) {
                held = false;
                pending_.push_back({{key, false}, now_ms});
            }
        }
    }

    void start(Key key, std::uint32_t duration_ms, std::uint32_t now_ms)
    {
        for (const TimedEdge& pending : pending_) {
            if (pending.edge.key == key && !pending.edge.down && static_cast<std::int32_t>(now_ms - pending.at_ms) < 0) {
                return;
            }
        }
        pending_.push_back({{key, true}, now_ms});
        pending_.push_back({{key, false}, now_ms + duration_ms});
    }

    void arrow(std::uint8_t final_byte, bool modified, std::uint32_t now_ms)
    {
        std::optional<Key> key;
        switch (final_byte) {
        case 'A':
            key = Key::Up;
            break;
        case 'B':
            key = Key::Down;
            break;
        case 'C':
            key = Key::Right;
            break;
        case 'D':
            key = Key::Left;
            break;
        default:
            break;
        }
        if (key) {
            start(*key, modified ? hold_ms : tap_ms, now_ms);
        }
    }

    void plain(std::uint8_t byte, std::uint32_t now_ms)
    {
        switch (byte) {
        case '\r':
        case '\n':
        case ' ':
            start(Key::Center, tap_ms, now_ms);
            break;
        case '\t':
            start(Key::Center, hold_ms, now_ms);
            break;
        case 0x7F:
        case 0x08:
            start(Key::Back, tap_ms, now_ms);
            break;
        case 'c':
            start(Key::Context, tap_ms, now_ms);
            break;
        case 'C':
            start(Key::Context, hold_ms, now_ms);
            break;
        case '=':
        case '+':
            start(Key::VolumeUp, tap_ms, now_ms);
            break;
        case '-':
        case '_':
            start(Key::VolumeDown, tap_ms, now_ms);
            break;
        case 'p':
            power_byte(now_ms);
            break;
        case 'P':
            start(Key::Power, hold_ms, now_ms);
            break;
        default:
            break;
        }
    }

    State state_ = State::Idle;
    std::string params_;
    std::string line_;
    std::uint32_t escape_at_ms_ = 0;
    std::uint32_t remote_seen_ms_ = 0;
    std::optional<std::uint32_t> power_first_ms_;
    bool power_held_ = false;
    std::uint32_t power_last_ms_ = 0;
    std::array<bool, all_keys.size()> remote_held_{};
    std::vector<TimedEdge> pending_;
};

}
