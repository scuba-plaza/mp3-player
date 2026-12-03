#include <Arduino.h>

#include "wrover/display.hpp"

namespace {

wrover::Display display;

}

void setup()
{
    Serial.begin(115200);
    display.init();
    display.setRotation(wrover::Display::rotation);
    display.fillScreen(TFT_BLACK);

    const std::int32_t w = wrover::Display::panel_width;
    const std::int32_t h = wrover::Display::panel_height;
    const std::int32_t square = 40;

    display.drawRect(0, 0, w, h, TFT_WHITE);
    display.fillRect(1, 1, square, square, TFT_RED);
    display.fillRect(w - 1 - square, 1, square, square, TFT_GREEN);
    display.fillRect(1, h - 1 - square, square, square, TFT_BLUE);
    display.fillRect(w - 1 - square, h - 1 - square, square, square, TFT_WHITE);

    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.setTextDatum(middle_center);
    display.setTextSize(2);
    display.drawString("TOP", w / 2, 20);
    display.drawString("BOTTOM", w / 2, h - 20);
    display.setTextSize(1);
    display.drawString("R G", w / 2, h / 2 - 12);
    display.drawString("B W", w / 2, h / 2 + 12);
    display.drawString(String(w) + " x " + String(h), w / 2, h / 2 + 36);

    Serial.printf("display %ld x %ld ready\n", static_cast<long>(w), static_cast<long>(h));
}

void loop()
{
    delay(1000);
}
