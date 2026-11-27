#include <Arduino.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "core/debouncer.hpp"
#include "core/key.hpp"
#include "core/protocol.hpp"

namespace {

struct Pin {
    std::uint8_t number;
    core::Key key;
};

constexpr std::array pins{
    Pin{5, core::Key::Up},
    Pin{6, core::Key::Right},
    Pin{20, core::Key::Down},
    Pin{21, core::Key::Left},
};

std::array<core::Debouncer, pins.size()> debouncers;

void send(core::Edge edge)
{
    const std::string line = core::to_line(edge);
    Serial.write(line.data(), line.size());
}

}

void setup()
{
    Serial.begin(115200);
    for (const Pin& pin : pins) {
        pinMode(pin.number, INPUT_PULLUP);
    }
}

void loop()
{
    const std::uint32_t now = millis();
    for (std::size_t i = 0; i < pins.size(); ++i) {
        const bool down = digitalRead(pins[i].number) == LOW;
        if (const std::optional<bool> edge = debouncers[i].update(down, now)) {
            send({pins[i].key, *edge});
        }
    }
}
