#pragma once

#include <optional>

#include <lvgl.h>

#include "core/view.hpp"
#include "ui/covers.hpp"
#include "ui/scene.hpp"

namespace ui {

class Renderer {
public:
    Renderer(lv_obj_t* screen, Covers& covers);

    void render(const core::View& view);

private:
    lv_obj_t* screen_;
    Scene scene_;
    std::optional<core::View> shown_;
};

}
