#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <lvgl.h>

#include "core/browse.hpp"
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
};

[[nodiscard]] std::int32_t row_height(RowSize size);

lv_obj_t* box(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h);
lv_obj_t* text(lv_obj_t* parent, const std::string& value, const lv_font_t& font, lv_color_t color);

void status_header(lv_obj_t* screen, const Status& status);
void title_bar(lv_obj_t* screen, const std::string& title, const std::string& position);
void subject_strip(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& kind, const core::Tinted& tint, Art art, Covers& covers);
void main_menu_strip(lv_obj_t* screen, std::int32_t y, const std::string& song, bool focused, const core::Tinted& tint, Art art, Covers& covers);
void row_list(lv_obj_t* screen, std::int32_t y, RowSize size, const std::vector<RowView>& rows, std::optional<std::size_t> focus, const core::Tinted& tint, Covers& covers);
void tile(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t size, std::optional<core::Color> fill, Art art, Covers& covers);
void empty_state(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& body);
void toast(lv_obj_t* screen, const std::string& message);
void volume_bar(lv_obj_t* screen, std::uint8_t volume, const core::Tinted& tint);
void progress_bar(lv_obj_t* screen, std::uint32_t position_ms, std::uint32_t length_ms, bool seeking, const core::Tinted& tint);
void letter_bubble(lv_obj_t* screen, char letter, const core::Tinted& tint);

}
