#include <Arduino.h>
#include <SD.h>

#include <array>
#include <cstdint>
#include <optional>

#include "wrover/sd_card.hpp"

namespace {

constexpr std::uint32_t repeat_ms = 3000;

std::optional<wrover::SdCard> card;

const char* type_name(sdcard_type_t type)
{
    switch (type) {
    case CARD_MMC:
        return "MMC";
    case CARD_SD:
        return "SD";
    case CARD_SDHC:
        return "SDHC";
    case CARD_NONE:
    case CARD_UNKNOWN:
        break;
    }
    return "unknown";
}

void check()
{
    if (!card->mount()) {
        Serial.println("sd card not mounted");
        return;
    }
    Serial.printf("sd card mounted, type %s, size %llu MB\n", type_name(SD.cardType()), SD.cardSize() / (1024ULL * 1024ULL));
    std::array<std::uint8_t, 18> header{};
    Serial.printf("PLAYER/HEADER.BIN %s\n", card->read("PLAYER/HEADER.BIN", 0, header) ?"reads" : "does not read");
}

}

void setup()
{
    Serial.begin(115200);
    card.emplace();
}

void loop()
{
    check();
    delay(repeat_ms);
}
