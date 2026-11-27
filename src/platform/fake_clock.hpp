#pragma once

#include <cstdint>

#include "platform/clock.hpp"

namespace platform {

class FakeClock final : public Clock {
public:
    [[nodiscard]] std::uint32_t now_ms() const override
    {
        return now_ms_;
    }

    void advance(std::uint32_t ms)
    {
        now_ms_ += ms;
    }

private:
    std::uint32_t now_ms_ = 0;
};

}
