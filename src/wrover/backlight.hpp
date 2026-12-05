#pragma once

#include <cstdint>

namespace wrover {

[[nodiscard]] constexpr std::uint8_t backlight_level(std::uint8_t percent)
{
    constexpr std::uint32_t full = 255;
    constexpr std::uint32_t whole = 100 * 100;
    return static_cast<std::uint8_t>((std::uint32_t{percent} * percent * full + whole / 2) / whole);
}

}
