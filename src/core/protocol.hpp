#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "core/key.hpp"

namespace core {

struct Edge {
    Key key;
    bool down;

    friend constexpr bool operator==(const Edge&, const Edge&) = default;
};

[[nodiscard]] constexpr std::string_view key_name(Key key)
{
    switch (key) {
    case Key::Up:
        return "UP";
    case Key::Down:
        return "DOWN";
    case Key::Left:
        return "LEFT";
    case Key::Right:
        return "RIGHT";
    case Key::Center:
        return "CENTER";
    case Key::Back:
        return "BACK";
    case Key::Context:
        return "CONTEXT";
    case Key::VolumeUp:
        return "VOLUP";
    case Key::VolumeDown:
        return "VOLDOWN";
    case Key::Power:
        return "POWER";
    }
    std::unreachable();
}

[[nodiscard]] inline std::string to_line(Edge edge)
{
    std::string line{edge.down ? "+" : "-"};
    line += key_name(edge.key);
    line += '\n';
    return line;
}

inline constexpr char remote_start = '\x01';

[[nodiscard]] inline std::string to_remote(Edge edge)
{
    return remote_start + to_line(edge);
}

inline constexpr std::string_view keep_alive_line = ".";

[[nodiscard]] inline std::string to_keep_alive()
{
    return std::string{remote_start} + std::string{keep_alive_line} + '\n';
}

[[nodiscard]] constexpr std::string_view trim_line_end(std::string_view line)
{
    if (line.ends_with('\n')) {
        line.remove_suffix(1);
    }
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return line;
}

[[nodiscard]] constexpr std::optional<Edge> parse_line(std::string_view line)
{
    line = trim_line_end(line);
    if (line.empty() || (line.front() != '+' && line.front() != '-')) {
        return std::nullopt;
    }
    const bool down = line.front() == '+';
    line.remove_prefix(1);
    for (const Key key : all_keys) {
        if (key_name(key) == line) {
            return Edge{key, down};
        }
    }
    return std::nullopt;
}

}
