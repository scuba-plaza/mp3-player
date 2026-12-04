#pragma once

#include <cstdint>

#include <LovyanGFX.hpp>

#include "wrover/pins.hpp"

namespace wrover {

class Display final : public lgfx::LGFX_Device {
public:
    static constexpr std::int32_t panel_width = 240;
    static constexpr std::int32_t panel_height = 280;
    static constexpr std::int32_t memory_height = 320;
    static constexpr std::int32_t offset_y = 20;
    static constexpr std::uint8_t rotation = 0;

    Display()
    {
        {
            auto config = bus_.config();
            config.spi_host = SPI3_HOST;
            config.spi_mode = 0;
            config.freq_write = 40'000'000;
            config.freq_read = 16'000'000;
            config.spi_3wire = true;
            config.use_lock = true;
            config.dma_channel = SPI_DMA_CH_AUTO;
            config.pin_sclk = pins::display_sclk;
            config.pin_mosi = pins::display_mosi;
            config.pin_miso = -1;
            config.pin_dc = pins::display_dc;
            bus_.config(config);
            panel_.setBus(&bus_);
        }
        {
            auto config = panel_.config();
            config.pin_cs = pins::display_cs;
            config.pin_rst = pins::display_rst;
            config.pin_busy = -1;
            config.panel_width = panel_width;
            config.panel_height = panel_height;
            config.memory_width = panel_width;
            config.memory_height = memory_height;
            config.offset_x = 0;
            config.offset_y = offset_y;
            config.offset_rotation = 0;
            config.invert = true;
            config.rgb_order = false;
            config.readable = false;
            config.bus_shared = false;
            panel_.config(config);
        }
        {
            auto config = light_.config();
            config.pin_bl = pins::display_bl;
            config.freq = 20'000;
            light_.config(config);
            panel_.setLight(&light_);
        }
        setPanel(&panel_);
    }

private:
    lgfx::Panel_ST7789 panel_;
    lgfx::Bus_SPI bus_;
    lgfx::Light_PWM light_;
};

}
