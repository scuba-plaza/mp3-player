#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace simulator {

bool write_png(const std::string& path, std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgb);

}
