#include <Arduino.h>
#include <esp_heap_caps.h>

#include <cstdint>

#include "wrover_debug/hooks.hpp"
#include "wrover_debug/report.hpp"

namespace wrover_debug {

namespace {

constexpr std::uint32_t memory_period_ms = 5000;

Every memory_due{memory_period_ms};

}

void print_memory()
{
    Serial.println(memory_line(heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
        heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL))
                       .c_str());
}

}

extern "C" void __real__Z4loopv();

extern "C" void __wrap__Z4loopv()
{
    __real__Z4loopv();
    if (wrover_debug::memory_due.due(millis())) {
        wrover_debug::print_memory();
    }
}
