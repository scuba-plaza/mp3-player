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
    Count,
};

inline constexpr std::uint8_t icon_count = static_cast<std::uint8_t>(Icon::Count);

}
