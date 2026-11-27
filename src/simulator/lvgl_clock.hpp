#pragma once

#include <cstdint>

#include <lvgl.h>

#include "platform/clock.hpp"

namespace simulator {

class LvglClock final : public platform::Clock {
public:
    [[nodiscard]] std::uint32_t now_ms() const override
    {
        return lv_tick_get();
    }
};

}
