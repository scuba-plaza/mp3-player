#pragma once

#include <esp_system.h>

namespace wrover {

[[nodiscard]] inline const char* restart_reason_name(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_POWERON:
        return "power on or EN button";
    case ESP_RST_EXT:
        return "reset pin";
    case ESP_RST_SW:
        return "software restart";
    case ESP_RST_PANIC:
        return "crash";
    case ESP_RST_INT_WDT:
        return "interrupt watchdog";
    case ESP_RST_TASK_WDT:
        return "task watchdog";
    case ESP_RST_WDT:
        return "watchdog";
    case ESP_RST_DEEPSLEEP:
        return "wake from power off";
    case ESP_RST_BROWNOUT:
        return "brownout";
    default:
        return "other";
    }
}

}
