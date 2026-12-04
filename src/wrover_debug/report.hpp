#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace wrover_debug {

[[nodiscard]] inline std::string memory_line(std::size_t free_bytes, std::size_t largest_block, std::size_t lowest_free)
{
    std::array<char, 96> text{};
    std::snprintf(text.data(), text.size(), "[mem] internal free %u, largest block %u, lowest %u",
        static_cast<unsigned>(free_bytes), static_cast<unsigned>(largest_block), static_cast<unsigned>(lowest_free));
    return text.data();
}

class Every {
public:
    explicit constexpr Every(std::uint32_t period_ms)
        : period_ms_{period_ms}
    {
    }

    [[nodiscard]] bool due(std::uint32_t now_ms)
    {
        if (last_ms_ && now_ms - *last_ms_ < period_ms_) {
            return false;
        }
        last_ms_ = now_ms;
        return true;
    }

private:
    std::uint32_t period_ms_;
    std::optional<std::uint32_t> last_ms_;
};

}
