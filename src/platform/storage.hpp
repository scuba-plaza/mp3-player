#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace platform {

class Storage {
public:
    virtual ~Storage() = default;
    virtual bool write(std::string_view name, std::span<const std::uint8_t> data) = 0;
    [[nodiscard]] virtual std::optional<std::vector<std::uint8_t>> read(std::string_view name) const = 0;
};

}
