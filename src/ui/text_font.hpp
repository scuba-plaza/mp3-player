#pragma once

#include <cstdint>
#include <string_view>

#include <lvgl.h>

namespace ui {

[[nodiscard]] const lv_font_t& text_font(const lv_font_t& font, std::string_view text);
[[nodiscard]] std::int32_t text_height(const lv_font_t& font, std::string_view text, std::int32_t lines);

}
