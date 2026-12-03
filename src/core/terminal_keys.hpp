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

class TerminalKeys {
public:
    static constexpr std::uint32_t tap_ms = 80;
    static constexpr std::uint32_t hold_ms = 1000;
    static constexpr std::uint32_t escape_ms = 50;

    void feed(std::uint8_t byte, std::uint32_t now_ms)
    {
        switch (state_) {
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

    [[nodiscard]] std::vector<Edge> take(std::uint32_t now_ms)
    {
        if (state_ == State::Escape && now_ms - escape_at_ms_ >= escape_ms) {
            state_ = State::Idle;
            start(Key::Back, tap_ms, now_ms);
        }
        std::vector<Edge> due;
        std::vector<Pending> later;
        for (const Pending& pending : pending_) {
            if (static_cast<std::int32_t>(now_ms - pending.at_ms) >= 0) {
                due.push_back(pending.edge);
                if (!pending.edge.down) {
                    busy_[static_cast<std::size_t>(pending.edge.key)] = false;
                }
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
    };

    struct Pending {
        Edge edge;
        std::uint32_t at_ms;
    };

    void start(Key key, std::uint32_t duration_ms, std::uint32_t now_ms)
    {
        const std::size_t index = static_cast<std::size_t>(key);
        if (busy_[index]) {
            return;
        }
        busy_[index] = true;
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
            start(Key::Power, tap_ms, now_ms);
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
    std::uint32_t escape_at_ms_ = 0;
    std::array<bool, all_keys.size()> busy_{};
    std::vector<Pending> pending_;
};

}
