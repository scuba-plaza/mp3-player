#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace core {

inline constexpr std::size_t id3v2_header_size = 10;
inline constexpr std::size_t id3v1_size = 128;

[[nodiscard]] inline std::optional<std::uint32_t> id3v2_size(std::span<const std::uint8_t> head)
{
    if (head.size() < id3v2_header_size || head[0] != 'I' || head[1] != 'D' || head[2] != '3' || head[3] == 0xFF || head[4] == 0xFF) {
        return std::nullopt;
    }
    std::uint32_t body = 0;
    for (std::size_t i = 6; i < id3v2_header_size; ++i) {
        if (head[i] >= 0x80) {
            return std::nullopt;
        }
        body = (body << 7U) | head[i];
    }
    const bool footer = (head[5] & 0x10U) != 0;
    return static_cast<std::uint32_t>(body + id3v2_header_size * (footer ? 2 : 1));
}

[[nodiscard]] inline bool is_id3v1(std::span<const std::uint8_t> tail)
{
    return tail.size() >= 3 && tail[0] == 'T' && tail[1] == 'A' && tail[2] == 'G';
}

}
