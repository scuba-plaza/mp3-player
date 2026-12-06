#include <Arduino.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>

#include "wrover/pins.hpp"
#include "wrover_debug/hooks.hpp"
#include "wrover_debug/report.hpp"

namespace wrover_debug {

namespace {

PinLog pin_log;
KeyLog key_log;

void note_pin(std::uint8_t pin, bool high)
{
    if (std::ranges::find(wrover::pins::buttons, pin, &wrover::pins::Button::pin) == wrover::pins::buttons.end()) {
        return;
    }
    if (const std::optional<std::string> line = pin_log.read(pin, high)) {
        Serial.println(line->c_str());
    }
}

}

void print_pending_keys(std::uint32_t now_ms)
{
    for (const std::string& line : key_log.take(now_ms)) {
        Serial.println(line.c_str());
    }
}

}

extern "C" decltype(digitalRead) __real_digitalRead, __wrap_digitalRead;

extern "C" int __wrap_digitalRead(std::uint8_t pin)
{
    const int level = __real_digitalRead(pin);
    wrover_debug::note_pin(pin, level == HIGH);
    return level;
}

extern "C" int __real__ZN14HardwareSerial4readEv(HardwareSerial* serial);

extern "C" int __wrap__ZN14HardwareSerial4readEv(HardwareSerial* serial)
{
    const int value = __real__ZN14HardwareSerial4readEv(serial);
    if (serial == &Serial && value >= 0) {
        wrover_debug::key_log.byte(static_cast<std::uint8_t>(value), millis());
    }
    return value;
}
