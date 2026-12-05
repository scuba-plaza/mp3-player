#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <lvgl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <utility>

#include "core/app.hpp"
#include "core/debouncer.hpp"
#include "core/key.hpp"
#include "core/key_recognizer.hpp"
#include "core/library.hpp"
#include "core/player.hpp"
#include "core/protocol.hpp"
#include "core/terminal_keys.hpp"
#include "ui/covers.hpp"
#include "ui/render.hpp"
#include "wrover/backlight.hpp"
#include "wrover/display.hpp"
#include "wrover/media.hpp"
#include "wrover/memory.hpp"
#include "wrover/millis_clock.hpp"
#include "wrover/nvs_storage.hpp"
#include "wrover/pins.hpp"
#include "wrover/restart_reason.hpp"
#include "wrover/sd_card.hpp"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr std::uint32_t redraw_ms = 250;
constexpr std::uint32_t power_off_delay_ms = 1000;
constexpr std::uint32_t loop_delay_ms = 5;
constexpr std::uint8_t placeholder_battery = 100;
constexpr std::size_t buffer_lines = 16;
constexpr std::size_t buffer_bytes = wrover::Display::panel_width * buffer_lines * sizeof(std::uint16_t);
constexpr auto backlight_pin = static_cast<gpio_num_t>(wrover::pins::display_bl);

void release_backlight()
{
    rtc_gpio_hold_dis(backlight_pin);
    rtc_gpio_deinit(backlight_pin);
}

void hold_backlight_off()
{
    rtc_gpio_init(backlight_pin);
    rtc_gpio_set_direction(backlight_pin, RTC_GPIO_MODE_OUTPUT_ONLY);
    rtc_gpio_set_level(backlight_pin, 0);
    rtc_gpio_hold_en(backlight_pin);
}

void flush(lv_display_t* display, const lv_area_t* area, std::uint8_t* pixels)
{
    wrover::Display& tft = *static_cast<wrover::Display*>(lv_display_get_user_data(display));
    lv_draw_rgb565_swap(pixels, lv_area_get_size(area));
    tft.pushImageDMA(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area), reinterpret_cast<const lgfx::swap565_t*>(pixels));
}

void wait_for_flush(lv_display_t* display)
{
    static_cast<wrover::Display*>(lv_display_get_user_data(display))->waitDMA();
}

std::uint32_t tick()
{
    return millis();
}

class Firmware {
public:
    Firmware()
    {
        release_backlight();
        display_.init();
        display_.setBrightness(0);
        display_.setRotation(wrover::Display::rotation);
        display_.fillScreen(TFT_BLACK);
        display_.startWrite();

        lv_init();
        lv_tick_set_cb(tick);
        lv_display_t* screen = lv_display_create(wrover::Display::panel_width, wrover::Display::panel_height);
        lv_display_set_color_format(screen, LV_COLOR_FORMAT_RGB565);
        void* first = heap_caps_malloc(buffer_bytes, MALLOC_CAP_DMA);
        void* second = heap_caps_malloc(buffer_bytes, MALLOC_CAP_DMA);
        lv_display_set_buffers(screen, first, second, buffer_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
        lv_display_set_flush_cb(screen, flush);
        lv_display_set_flush_wait_cb(screen, wait_for_flush);
        lv_display_set_user_data(screen, &display_);
        renderer_.emplace(lv_screen_active(), covers_);

        for (const wrover::pins::Button& button : wrover::pins::buttons) {
            pinMode(button.pin, INPUT_PULLUP);
        }
        app_.set_battery(placeholder_battery);
        app_.load();
        Serial.printf("sd card %s\n", card_.mounted() ? "mounted" : "not mounted");
        media_.begin(player_);
    }

    void step()
    {
        const std::uint32_t now = millis();
        for (std::size_t i = 0; i < wrover::pins::buttons.size(); ++i) {
            const wrover::pins::Button& button = wrover::pins::buttons[i];
            const bool down = digitalRead(button.pin) == LOW;
            if (const std::optional<bool> edge = debouncers_[i].update(down, now)) {
                apply({button.key, *edge}, now);
            }
        }
        while (Serial.available() > 0) {
            terminal_.feed(static_cast<std::uint8_t>(Serial.read()), now);
        }
        for (const core::TimedEdge due : terminal_.take(now)) {
            apply(due.edge, due.at_ms);
        }
        for (const core::KeyEvent event : keys_.take(now)) {
            app_.handle(event);
            dirty_ = true;
        }
        media_.poll();
        app_.tick();
        if (app_.powered_off()) {
            if (off_at_ == 0) {
                off_at_ = now;
            }
            else if (now - off_at_ >= power_off_delay_ms) {
                sleep();
            }
        }
        if (dirty_ || now - drawn_at_ >= redraw_ms) {
            renderer_->render(app_.view());
            drawn_at_ = now;
            dirty_ = false;
        }
        lv_timer_handler();
        if (const std::uint8_t level = wrover::backlight_level(app_.brightness()); level != backlight_) {
            display_.setBrightness(level);
            backlight_ = level;
        }
        delay(loop_delay_ms);
    }

private:
    static constexpr std::uint8_t power_pin = 0;

    void apply(core::Edge edge, std::uint32_t now)
    {
        if (edge.down) {
            keys_.press(edge.key, now);
        }
        else {
            keys_.release(edge.key, now);
        }
    }

    void sleep()
    {
        media_.end();
        display_.waitDMA();
        display_.endWrite();
        display_.sleep();
        while (digitalRead(power_pin) == LOW) {
            delay(10);
        }
        hold_backlight_off();
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(power_pin), 0);
        esp_deep_sleep_start();
    }

    wrover::MillisClock clock_;
    wrover::SdCard card_;
    wrover::NvsStorage storage_;
    wrover::Display display_;
    std::optional<core::Library> library_;
    wrover::Media media_{clock_, SD, library_};
    core::Player player_{media_.audio(), clock_};
    core::App app_{player_, clock_, storage_, media_.bluetooth(), [this]() {
        card_.mount();
        std::expected<core::Library, core::LibraryError> opened = core::Library::open(card_);
        library_.reset();
        if (opened) {
            library_.emplace(*opened);
        }
        return core::Card{card_.mounted(), std::move(opened)};
    }};
    ui::Covers covers_{[this]() { return library_ ? &*library_ : nullptr; }};
    std::optional<ui::Renderer> renderer_;
    std::array<core::Debouncer, wrover::pins::buttons.size()> debouncers_{};
    core::KeyRecognizer keys_;
    core::TerminalKeys terminal_;
    std::uint32_t off_at_ = 0;
    std::uint32_t drawn_at_ = 0;
    std::uint8_t backlight_ = 0;
    bool dirty_ = true;
};

std::optional<Firmware> firmware;

}

void setup()
{
    Serial.begin(115200);
    Serial.printf("psram %u bytes, heap %u bytes\n", static_cast<unsigned>(ESP.getPsramSize()), static_cast<unsigned>(ESP.getFreeHeap()));
    const esp_reset_reason_t reason = esp_reset_reason();
    Serial.printf("restart reason: %s (%d)\n", wrover::restart_reason_name(reason), static_cast<int>(reason));
    heap_caps_malloc_extmem_enable(wrover::memory::internal_below);
    firmware.emplace();
}

void loop()
{
    firmware->step();
}
