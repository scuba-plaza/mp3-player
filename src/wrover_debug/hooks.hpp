#pragma once

#include <cstdint>

namespace wrover_debug {

void print_memory();
void print_stored_crash();
void print_pending_keys(std::uint32_t now_ms);

}
