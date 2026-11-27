#pragma once

#include <lvgl.h>

#include "core/view.hpp"
#include "ui/covers.hpp"

namespace ui {

void render(lv_obj_t* screen, const core::View& view, Covers& covers);

}
