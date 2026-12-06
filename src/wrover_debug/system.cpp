#include <Arduino.h>
#include <esp_app_desc.h>
#include <esp_core_dump.h>
#include <esp_err.h>
#include <esp_heap_caps.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "wrover_debug/hooks.hpp"
#include "wrover_debug/report.hpp"

namespace wrover_debug {

namespace {

constexpr std::uint32_t memory_period_ms = 5000;
constexpr unsigned long serial_baud = 115200;

Every memory_due{memory_period_ms};

template <typename Character, std::size_t Size>
[[nodiscard]] std::string_view text_of(const Character (&field)[Size])
{
    const char* start = reinterpret_cast<const char*>(field);
    return {start, strnlen(start, Size)};
}

}

void print_memory()
{
    Serial.println(memory_line(heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
        heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL))
                       .c_str());
}

void print_stored_crash()
{
    const auto summary = std::make_unique<esp_core_dump_summary_t>();
    esp_err_t status = esp_core_dump_image_check();
    if (status == ESP_OK) {
        status = esp_core_dump_get_summary(summary.get());
    }
    if (status != ESP_OK) {
        Serial.printf("[crash] no readable dump (%s)\n", esp_err_to_name(status));
        return;
    }
    std::array<char, APP_ELF_SHA256_SZ> running{};
    esp_app_get_elf_sha256(running.data(), running.size());
    const esp_core_dump_bt_info_t& trace = summary->exc_bt_info;
    const Crash crash{
        text_of(summary->exc_task),
        summary->ex_info.exc_cause,
        summary->exc_pc,
        summary->ex_info.exc_vaddr,
        std::span{trace.bt, std::min<std::size_t>(trace.depth, std::size(trace.bt))},
        trace.corrupted,
        text_of(summary->app_elf_sha256),
        running.data(),
    };
    for (const std::string& line : crash_lines(crash)) {
        Serial.println(line.c_str());
    }
}

}

extern "C" void __real__Z5setupv();

extern "C" void __wrap__Z5setupv()
{
    Serial.begin(wrover_debug::serial_baud);
    wrover_debug::print_stored_crash();
    Serial.flush();
    __real__Z5setupv();
}

extern "C" void __real__Z4loopv();

extern "C" void __wrap__Z4loopv()
{
    __real__Z4loopv();
    wrover_debug::print_pending_keys(millis());
    if (wrover_debug::memory_due.due(millis())) {
        wrover_debug::print_memory();
    }
}
