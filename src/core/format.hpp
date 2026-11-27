#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <string>

namespace core {

[[nodiscard]] inline std::string clock(std::uint32_t ms)
{
    const std::uint32_t seconds = ms / 1000;
    return std::format("{}:{:02}", seconds / 60, seconds % 60);
}

[[nodiscard]] inline std::string length_text(std::uint32_t ms)
{
    const std::uint32_t minutes = ms / 60'000;
    if (minutes < 60) {
        return std::format("{} min", minutes);
    }
    if (minutes % 60 == 0) {
        return std::format("{} h", minutes / 60);
    }
    return std::format("{} h {} min", minutes / 60, minutes % 60);
}

[[nodiscard]] inline std::string date_text(std::uint16_t days)
{
    constexpr std::array<const char*, 12> months{"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::chrono::year_month_day date{std::chrono::sys_days{std::chrono::days{days}}};
    return std::format("{} {} {}", static_cast<unsigned>(date.day()), months[static_cast<unsigned>(date.month()) - 1], static_cast<int>(date.year()));
}

[[nodiscard]] inline std::string songs_text(std::uint16_t count)
{
    return count == 1 ? std::string{"1 song"} : std::format("{} songs", count);
}

}
