#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <lvgl.h>

#include "core/browse.hpp"
#include "core/icon.hpp"
#include "core/tint.hpp"
#include "core/view.hpp"
#include "ui/covers.hpp"

namespace ui {

using core::RowLook;
using core::RowSize;
using RowView = core::ViewRow;
using Status = core::StatusView;

struct Art {
    std::optional<std::uint16_t> cover;
    std::optional<core::Mosaic> mosaic;
    std::optional<core::Icon> icon;
};

struct Progress {
    std::int32_t filled;
    bool seeking;
    std::string elapsed;
    std::string remaining;

    bool operator==(const Progress&) const = default;
};

[[nodiscard]] std::int32_t row_height(RowSize size);
[[nodiscard]] Progress progress_of(std::uint32_t position_ms, std::uint32_t length_ms, bool seeking);

lv_obj_t* box(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h);
lv_obj_t* icon(lv_obj_t* parent, core::Icon glyph, std::int32_t size, lv_color_t color);
lv_obj_t* text(lv_obj_t* parent, const std::string& value, const lv_font_t& font, lv_color_t color);

void status_header(lv_obj_t* screen, const Status& status);
void title_bar(lv_obj_t* screen, const std::string& title, const std::string& position);
void subject_strip(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& kind, const core::Tinted& tint, Art art, Covers& covers);
void main_menu_strip(lv_obj_t* screen, std::int32_t y, const std::string& song, bool focused, const core::Tinted& tint, Art art, Covers& covers);
void row_box(lv_obj_t* screen, std::int32_t y, std::int32_t height, const RowView& view, std::optional<core::Color> highlight, Covers& covers);
void tile(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t size, std::optional<core::Color> fill, Art art, Covers& covers);
void empty_state(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& body, std::optional<core::Icon> glyph);
void toast(lv_obj_t* screen, const std::string& message, std::optional<core::Icon> glyph);
void volume_bar(lv_obj_t* screen, std::uint8_t volume, const core::Tinted& tint);
void progress_bar(lv_obj_t* screen, const Progress& progress, const core::Tinted& tint);
void letter_bubble(lv_obj_t* screen, char letter, const core::Tinted& tint);

}
