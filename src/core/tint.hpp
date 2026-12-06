#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace core {

struct Color {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;

    friend constexpr bool operator==(const Color&, const Color&) = default;
};

[[nodiscard]] constexpr Color hex(std::uint32_t rgb)
{
    return {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8), static_cast<std::uint8_t>(rgb)};
}

namespace palette {

inline constexpr Color ground = hex(0x121413);
inline constexpr Color ink = hex(0xF0EFE8);
inline constexpr Color secondary = hex(0xA3A7A2);
inline constexpr Color rule = hex(0x2B2E2C);
inline constexpr Color on_tint = hex(0x101211);
inline constexpr Color inactive = hex(0x5E625D);
inline constexpr Color neutral = hex(0xF0EFE8);

}

[[nodiscard]] inline Color mix(Color over, Color under, double amount)
{
    const auto channel = [amount](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(std::lround(a * amount + b * (1 - amount)));
    };
    return {channel(over.r, under.r), channel(over.g, under.g), channel(over.b, under.b)};
}

[[nodiscard]] inline double luminance(Color color)
{
    const auto linear = [](std::uint8_t channel) {
        const double c = channel / 255.0;
        return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.r) + 0.7152 * linear(color.g) + 0.0722 * linear(color.b);
}

[[nodiscard]] inline double contrast(Color a, Color b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

struct Tinted {
    Color tint;
    Color surface;
    Color now_playing;
    Color secondary;
    Color progress_track;

    friend constexpr bool operator==(const Tinted&, const Tinted&) = default;
};

[[nodiscard]] inline Tinted tinted(Color tint)
{
    const Color surface = mix(tint, palette::ground, 0.20);
    return {tint, surface, mix(tint, palette::ground, 0.14), mix(palette::ink, surface, 0.68), mix(palette::ink, palette::ground, 0.18)};
}

}
