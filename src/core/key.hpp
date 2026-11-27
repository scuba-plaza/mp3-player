#pragma once

#include <array>
#include <cstdint>

namespace core {

enum class Key : std::uint8_t {
    Up,
    Down,
    Left,
    Right,
    Center,
    Back,
    Context,
    VolumeUp,
    VolumeDown,
    Power,
};

inline constexpr std::array all_keys{
    Key::Up,
    Key::Down,
    Key::Left,
    Key::Right,
    Key::Center,
    Key::Back,
    Key::Context,
    Key::VolumeUp,
    Key::VolumeDown,
    Key::Power,
};

enum class Press : std::uint8_t {
    Short,
    Long,
    Repeat,
    LongRelease,
};

struct KeyEvent {
    Key key;
    Press press;

    friend constexpr bool operator==(const KeyEvent&, const KeyEvent&) = default;
};

}
