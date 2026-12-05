#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <optional>
#include <vector>

#include <lvgl.h>

#include "core/library.hpp"

namespace ui {

class Covers {
public:
    using Source = std::function<const core::Library*()>;
    static constexpr std::size_t capacity = 96;

    explicit Covers(Source source);
    ~Covers();

    Covers(const Covers&) = delete;
    Covers& operator=(const Covers&) = delete;

    const lv_image_dsc_t* cover(std::uint16_t size, std::uint16_t index);
    const lv_image_dsc_t* mosaic(core::Mosaic mosaic);
    void keep(const lv_image_dsc_t* image);

private:
    struct Entry {
        std::uint16_t size;
        std::uint16_t index;
        std::optional<core::Kind> mosaic;
        std::vector<std::uint8_t> pixels;
        lv_image_dsc_t dsc;
    };

    const lv_image_dsc_t* load(std::uint16_t size, std::uint16_t index, std::optional<core::Kind> mosaic);
    void forget_all();

    Source source_;
    const core::Library* library_ = nullptr;
    std::list<Entry> entries_;
};

}
