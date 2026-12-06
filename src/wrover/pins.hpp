#pragma once

#include <array>
#include <cstdint>

#include "core/key.hpp"

namespace wrover::pins {

constexpr std::int8_t display_sclk = 18;
constexpr std::int8_t display_mosi = 23;
constexpr std::int8_t display_cs = 5;
constexpr std::int8_t display_dc = 21;
constexpr std::int8_t display_rst = 22;
constexpr std::int8_t display_bl = 4;

constexpr std::int8_t sd_sclk = 14;
constexpr std::int8_t sd_mosi = 13;
constexpr std::int8_t sd_miso = 19;
constexpr std::int8_t sd_cs = 15;

struct Button {
    std::uint8_t pin;
    core::Key key;
};

constexpr std::array buttons{
    Button{32, core::Key::Up},
    Button{33, core::Key::Down},
    Button{25, core::Key::Left},
    Button{26, core::Key::Right},
    Button{27, core::Key::Center},
    Button{2, core::Key::Back},
    Button{0, core::Key::Power},
};

}
