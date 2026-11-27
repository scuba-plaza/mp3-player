#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace platform {

class Card {
public:
    virtual ~Card() = default;
    [[nodiscard]] virtual bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const = 0;
};

}
