#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "core/key.hpp"

namespace core {

class KeyRecognizer {
public:
    static constexpr std::uint32_t long_ms = 500;
    static constexpr std::uint32_t repeat_ms = 125;

    void press(Key key, std::uint32_t now_ms)
    {
        State& state = states_[index(key)];
        state.down = true;
        state.held = false;
        state.next_ms = now_ms + long_ms;
    }

    void release(Key key, std::uint32_t now_ms)
    {
        State& state = states_[index(key)];
        if (!state.down) {
            return;
        }
        fire_due(key, state, now_ms);
        state.down = false;
        events_.push_back({key, state.held ? Press::LongRelease : Press::Short});
    }

    [[nodiscard]] std::vector<KeyEvent> take(std::uint32_t now_ms)
    {
        for (const Key key : all_keys) {
            State& state = states_[index(key)];
            if (state.down) {
                fire_due(key, state, now_ms);
            }
        }
        std::vector<KeyEvent> events;
        events.swap(events_);
        return events;
    }

private:
    struct State {
        bool down = false;
        bool held = false;
        std::uint32_t next_ms = 0;
    };

    [[nodiscard]] static constexpr std::size_t index(Key key)
    {
        return static_cast<std::size_t>(key);
    }

    void fire_due(Key key, State& state, std::uint32_t now_ms)
    {
        while (static_cast<std::int32_t>(now_ms - state.next_ms) >= 0) {
            events_.push_back({key, state.held ? Press::Repeat : Press::Long});
            state.held = true;
            state.next_ms += repeat_ms;
        }
    }

    std::array<State, all_keys.size()> states_{};
    std::vector<KeyEvent> events_;
};

}
