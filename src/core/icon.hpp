#pragma once

#include <cstdint>

namespace core {

enum class Icon : std::uint8_t {
    Note,
    Card,
    Power,
    Queue,
    QueueAdd,
    Bluetooth,
    List,
    Record,
    Sun,
    Moon,
    Repeat,
    Sort,
    Plus,
    Seek,
};

inline constexpr std::uint8_t icon_count = 14;

}
