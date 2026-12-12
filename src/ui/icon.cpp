#include <array>
#include <cmath>
#include <cstdint>
#include <span>

#include "ui/components.hpp"

namespace ui {
namespace {

enum class Shape : std::uint8_t {
    Line,
    Dot,
    Arc,
};

struct Stroke {
    Shape shape;
    float x;
    float y;
    float x2;
    float y2;
    float radius;
    float from;
    float to;
};

constexpr Stroke line(float x1, float y1, float x2, float y2)
{
    return {.shape = Shape::Line, .x = x1, .y = y1, .x2 = x2, .y2 = y2, .radius = 0, .from = 0, .to = 0};
}

constexpr Stroke dot(float x, float y, float radius)
{
    return {.shape = Shape::Dot, .x = x, .y = y, .x2 = 0, .y2 = 0, .radius = radius, .from = 0, .to = 0};
}

constexpr Stroke arc(float x, float y, float radius, float from, float to)
{
    return {.shape = Shape::Arc, .x = x, .y = y, .x2 = 0, .y2 = 0, .radius = radius, .from = from, .to = to};
}

constexpr Stroke ring(float x, float y, float radius)
{
    return arc(x, y, radius, 0, 360);
}

constexpr std::array note{
    ring(7, 17, 2.5f), ring(17, 15, 2.5f),
    line(9.5f, 17, 9.5f, 6.5f), line(19.5f, 15, 19.5f, 4.5f), line(9.5f, 7, 19.5f, 5),
};

constexpr std::array card{
    line(6, 2, 14, 2), line(14, 2, 18, 6), line(18, 6, 18, 22), line(18, 22, 6, 22), line(6, 22, 6, 2),
    line(9.5f, 6, 9.5f, 9.5f), line(13, 6.5f, 13, 9.5f),
};

constexpr std::array power{
    arc(12, 13, 8, 310, 230), line(12, 3, 12, 12),
};

constexpr std::array queue{
    line(3, 6, 21, 6), line(3, 12, 13, 12), line(3, 18, 9, 18),
    line(14, 14, 14, 22), line(14, 14, 21, 18), line(14, 22, 21, 18),
};

constexpr std::array queue_add{
    line(3, 6, 21, 6), line(3, 12, 12, 12), line(3, 18, 12, 18),
    line(18, 13, 18, 21), line(14, 17, 22, 17),
};

constexpr std::array bluetooth{
    line(7, 7, 17, 17), line(17, 17, 12, 22), line(12, 22, 12, 2), line(12, 2, 17, 7), line(17, 7, 7, 17),
};

constexpr std::array list{
    line(5, 6, 19, 6), line(5, 12, 19, 12), line(5, 18, 19, 18),
};

constexpr std::array record{
    ring(12, 12, 9), dot(12, 12, 3),
};

constexpr std::array sun{
    ring(12, 12, 4),
    line(12, 2, 12, 5), line(12, 19, 12, 22), line(2, 12, 5, 12), line(19, 12, 22, 12),
    line(4.9f, 4.9f, 7, 7), line(17, 17, 19.1f, 19.1f), line(19.1f, 4.9f, 17, 7), line(7, 17, 4.9f, 19.1f),
};

constexpr std::array moon{
    arc(12, 12, 9, 0, 270), arc(16, 8, 6.4f, 38.7f, 231.3f),
};

constexpr std::array repeat{
    line(3, 11, 3, 8), line(3, 8, 5, 6), line(5, 6, 21, 6), line(17, 2, 21, 6), line(21, 6, 17, 10),
    line(21, 13, 21, 16), line(21, 16, 19, 18), line(19, 18, 3, 18), line(7, 14, 3, 18), line(3, 18, 7, 22),
};

constexpr std::array sort{
    line(7, 4, 7, 20), line(3, 16, 7, 20), line(7, 20, 11, 16),
    line(14, 5, 21, 5), line(14, 10, 19, 10), line(14, 15, 17, 15),
};

constexpr std::array plus{
    line(12, 5, 12, 19), line(5, 12, 19, 12),
};

constexpr std::array seek{
    line(3, 5, 3, 19), line(3, 5, 12, 12), line(3, 19, 12, 12),
    line(12, 5, 12, 19), line(12, 5, 21, 12), line(12, 19, 21, 12),
};

std::span<const Stroke> strokes_of(core::Icon icon)
{
    switch (icon) {
    case core::Icon::Note:
        return note;
    case core::Icon::Card:
        return card;
    case core::Icon::Power:
        return power;
    case core::Icon::Queue:
        return queue;
    case core::Icon::QueueAdd:
        return queue_add;
    case core::Icon::Bluetooth:
        return bluetooth;
    case core::Icon::List:
        return list;
    case core::Icon::Record:
        return record;
    case core::Icon::Sun:
        return sun;
    case core::Icon::Moon:
        return moon;
    case core::Icon::Repeat:
        return repeat;
    case core::Icon::Sort:
        return sort;
    case core::Icon::Plus:
        return plus;
    case core::Icon::Seek:
        return seek;
    case core::Icon::Count:
        break;
    }
    return {};
}

void draw(lv_event_t* event)
{
    lv_obj_t* object = lv_event_get_current_target_obj(event);
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t box;
    lv_obj_get_coords(object, &box);
    const std::int32_t size = lv_area_get_width(&box);
    const lv_color_t color = lv_obj_get_style_line_color(object, LV_PART_MAIN);
    const std::int32_t width = (size + 6) / 12;
    const auto at = [&](float units) {
        return static_cast<std::int32_t>(std::lround(units * static_cast<float>(size) / 24.0f));
    };
    const auto x = [&](float units) {
        return box.x1 + at(units);
    };
    const auto y = [&](float units) {
        return box.y1 + at(units);
    };
    for (const Stroke& stroke : strokes_of(static_cast<core::Icon>(reinterpret_cast<std::uintptr_t>(lv_obj_get_user_data(object))))) {
        switch (stroke.shape) {
        case Shape::Line: {
            lv_draw_line_dsc_t dsc;
            lv_draw_line_dsc_init(&dsc);
            dsc.color = color;
            dsc.width = width;
            dsc.round_start = 1;
            dsc.round_end = 1;
            dsc.p1 = {x(stroke.x), y(stroke.y)};
            dsc.p2 = {x(stroke.x2), y(stroke.y2)};
            lv_draw_line(layer, &dsc);
            break;
        }
        case Shape::Arc: {
            lv_draw_arc_dsc_t dsc;
            lv_draw_arc_dsc_init(&dsc);
            dsc.color = color;
            dsc.width = width;
            dsc.center = {x(stroke.x), y(stroke.y)};
            dsc.radius = static_cast<std::uint16_t>(at(stroke.radius) + width / 2);
            dsc.start_angle = static_cast<std::int32_t>(std::lround(stroke.from));
            dsc.end_angle = static_cast<std::int32_t>(std::lround(stroke.to));
            lv_draw_arc(layer, &dsc);
            break;
        }
        case Shape::Dot: {
            lv_draw_rect_dsc_t dsc;
            lv_draw_rect_dsc_init(&dsc);
            dsc.bg_color = color;
            dsc.bg_opa = LV_OPA_COVER;
            dsc.radius = LV_RADIUS_CIRCLE;
            const std::int32_t radius = at(stroke.radius);
            const lv_area_t area{x(stroke.x) - radius, y(stroke.y) - radius, x(stroke.x) + radius, y(stroke.y) + radius};
            lv_draw_rect(layer, &dsc, &area);
            break;
        }
        }
    }
}

}

lv_obj_t* icon(lv_obj_t* parent, core::Icon glyph, std::int32_t size, lv_color_t color)
{
    lv_obj_t* object = box(parent, 0, 0, size, size);
    lv_obj_set_user_data(object, reinterpret_cast<void*>(static_cast<std::uintptr_t>(glyph)));
    lv_obj_set_style_line_color(object, color, LV_PART_MAIN);
    lv_obj_add_event_cb(object, draw, LV_EVENT_DRAW_MAIN, nullptr);
    return object;
}

}
