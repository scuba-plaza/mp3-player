#include "ui/covers.hpp"

#include <utility>

#include <src/misc/cache/instance/lv_image_cache.h>

namespace ui {

Covers::Covers(Source source)
    : source_{std::move(source)}
{
}

Covers::~Covers()
{
    forget_all();
}

const lv_image_dsc_t* Covers::cover(std::uint16_t size, std::uint16_t index)
{
    return load(size, index, std::nullopt);
}

const lv_image_dsc_t* Covers::mosaic(core::Mosaic mosaic)
{
    return load(38, mosaic.index, mosaic.kind);
}

void Covers::keep(const lv_image_dsc_t* image)
{
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (&it->dsc == image) {
            entries_.splice(entries_.begin(), entries_, it);
            return;
        }
    }
}

const lv_image_dsc_t* Covers::load(std::uint16_t size, std::uint16_t index, std::optional<core::Kind> mosaic)
{
    const core::Library* library = source_();
    if (library != library_) {
        forget_all();
        library_ = library;
    }
    if (library_ == nullptr) {
        return nullptr;
    }
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        Entry& entry = *it;
        if (entry.size == size && entry.index == index && entry.mosaic == mosaic) {
            entries_.splice(entries_.begin(), entries_, it);
            return &entry.dsc;
        }
    }
    std::vector<std::uint8_t> pixels(2U * size * size);
    const bool read = mosaic ? library_->mosaic_pixels({*mosaic, index}, pixels) : library_->cover_pixels(size, index, pixels);
    if (!read) {
        return nullptr;
    }
    Entry& entry = entries_.emplace_front();
    entry.size = size;
    entry.index = index;
    entry.mosaic = mosaic;
    entry.pixels = std::move(pixels);
    lv_image_dsc_t& dsc = entry.dsc;
    dsc = lv_image_dsc_t{};
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    dsc.header.w = size;
    dsc.header.h = size;
    dsc.header.stride = 2U * size;
    dsc.data_size = static_cast<std::uint32_t>(entry.pixels.size());
    dsc.data = entry.pixels.data();
    if (entries_.size() > capacity) {
        lv_image_cache_drop(&entries_.back().dsc);
        entries_.pop_back();
    }
    return &entries_.front().dsc;
}

void Covers::forget_all()
{
    for (const auto& entry : entries_) {
        lv_image_cache_drop(&entry.dsc);
    }
    entries_.clear();
}

}
