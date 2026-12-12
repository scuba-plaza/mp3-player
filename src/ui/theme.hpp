#pragma once

#include <cstdint>

#include <lvgl.h>

#include "core/tint.hpp"

extern "C" {
extern const lv_font_t plex_12;
extern const lv_font_t plex_13;
extern const lv_font_t plex_14;
extern const lv_font_t plex_16_medium;
extern const lv_font_t plex_17_medium;
extern const lv_font_t plex_18_semibold;
extern const lv_font_t plex_18_bold;
extern const lv_font_t plex_20_medium;
extern const lv_font_t plex_20_bold;
extern const lv_font_t plex_22_bold;
extern const lv_font_t plex_28_bold;
extern const lv_font_t plex_32_bold;
extern const lv_font_t plex_12_tall;
extern const lv_font_t plex_13_tall;
extern const lv_font_t plex_14_tall;
extern const lv_font_t plex_16_medium_tall;
extern const lv_font_t plex_17_medium_tall;
extern const lv_font_t plex_18_semibold_tall;
extern const lv_font_t plex_18_bold_tall;
extern const lv_font_t plex_20_medium_tall;
extern const lv_font_t plex_20_bold_tall;
extern const lv_font_t plex_22_bold_tall;
extern const lv_font_t plex_28_bold_tall;
extern const lv_font_t plex_32_bold_tall;
}

namespace ui::theme {

inline constexpr std::int32_t screen_width = 240;
inline constexpr std::int32_t screen_height = 280;
inline constexpr std::int32_t edge = 14;
inline constexpr std::int32_t header_top = 12;
inline constexpr std::int32_t header_height = 18;
inline constexpr std::int32_t title_top = 32;
inline constexpr std::int32_t title_height = 34;
inline constexpr std::int32_t list_top = 68;
inline constexpr std::int32_t strip_top = 34;
inline constexpr std::int32_t strip_height = 46;
inline constexpr std::int32_t main_strip_height = 52;
inline constexpr std::int32_t small_row = 30;
inline constexpr std::int32_t medium_row = 40;
inline constexpr std::int32_t large_row = 48;
inline constexpr std::int32_t label_row = 24;
inline constexpr std::int32_t list_cover = 38;
inline constexpr std::int32_t strip_cover = 32;
inline constexpr std::int32_t main_strip_cover = 36;
inline constexpr std::int32_t now_playing_cover = 104;
inline constexpr std::int32_t progress_y = 238;
inline constexpr std::int32_t toast_height = 28;
inline constexpr std::int32_t volume_height = 36;
inline constexpr std::int32_t bubble_size = 44;
inline constexpr std::int32_t message_top = 78;
inline constexpr std::int32_t message_gap = 20;
inline constexpr std::int32_t message_icon = 24;
inline constexpr std::int32_t device_icon = 16;
inline constexpr std::int32_t toast_icon = 16;
inline constexpr std::int32_t state_icon = 14;
inline constexpr std::int32_t device_column = 32;

[[nodiscard]] inline lv_color_t color(core::Color c)
{
    return lv_color_make(c.r, c.g, c.b);
}

inline const lv_color_t ground = color(core::palette::ground);
inline const lv_color_t ink = color(core::palette::ink);
inline const lv_color_t secondary = color(core::palette::secondary);
inline const lv_color_t rule = color(core::palette::rule);
inline const lv_color_t on_tint = color(core::palette::on_tint);
inline const lv_color_t inactive = color(core::palette::inactive);

}
