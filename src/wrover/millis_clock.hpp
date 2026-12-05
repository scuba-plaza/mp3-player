#pragma once

#include <cstdint>

#include <Arduino.h>

#include "platform/clock.hpp"

namespace wrover {

class MillisClock final : public platform::Clock {
public:
    [[nodiscard]] std::uint32_t now_ms() const override
    {
        return millis();
    }
};

}
