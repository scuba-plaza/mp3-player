#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace platform {

class Files {
public:
    virtual ~Files() = default;
    [[nodiscard]] virtual std::optional<std::size_t> read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) = 0;
    virtual void close() = 0;
};

}
