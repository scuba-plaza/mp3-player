#pragma once

#include <cstdint>

namespace platform {

class Clock {
public:
    virtual ~Clock() = default;
    [[nodiscard]] virtual std::uint32_t now_ms() const = 0;
};

}
