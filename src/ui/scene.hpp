#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <lvgl.h>

#include "core/tint.hpp"
#include "core/view.hpp"
#include "ui/components.hpp"
#include "ui/covers.hpp"

namespace ui {

struct HeaderPart {
    Status status;

    bool operator==(const HeaderPart&) const = default;
};

struct TitlePart {
    std::string title;
    std::string position;

    bool operator==(const TitlePart&) const = default;
};

struct EmptyPart {
    std::int32_t y;
    std::string title;
    std::string body;
    std::optional<core::Icon> icon;

    bool operator==(const EmptyPart&) const = default;
};

struct SubjectPart {
    core::Strip strip;
    core::Tinted tint;

    bool operator==(const SubjectPart&) const = default;
};

struct PlayingStripPart {
    std::int32_t y;
    std::string song;
    bool focused;
    core::Tinted tint;
    std::optional<std::uint16_t> cover;

    bool operator==(const PlayingStripPart&) const = default;
};

struct SeparatorPart {
    std::int32_t y;

    bool operator==(const SeparatorPart&) const = default;
};

struct NotePart {
    std::int32_t y;
    std::string note;
    core::Color tone;

    bool operator==(const NotePart&) const = default;
};

struct RowPart {
    std::int32_t y;
    std::int32_t height;
    RowView row;
    std::optional<core::Color> highlight;

    bool operator==(const RowPart&) const = default;
};

struct SongPart {
    std::string title;
    std::string artist;
    std::string genre;
    std::string state;
    std::string mode;
    bool seeking;
    std::optional<std::uint16_t> cover;
    core::Tinted tint;

    bool operator==(const SongPart&) const = default;
};

struct ProgressPart {
    Progress progress;
    core::Tinted tint;

    bool operator==(const ProgressPart&) const = default;
};

struct LetterPart {
    std::size_t index;
    bool enabled;
    std::optional<core::Color> highlight;

    bool operator==(const LetterPart&) const = default;
};

struct LetterFooterPart {
    std::size_t focus;
    std::string count;
    core::Color tone;
    std::vector<RowView> preview_rows;

    bool operator==(const LetterFooterPart&) const = default;
};

struct BubblePart {
    char letter;
    core::Tinted tint;

    bool operator==(const BubblePart&) const = default;
};

struct VolumePart {
    std::uint8_t volume;
    core::Tinted tint;

    bool operator==(const VolumePart&) const = default;
};

struct ToastPart {
    std::string message;
    std::optional<core::Icon> icon;

    bool operator==(const ToastPart&) const = default;
};

using Part = std::variant<HeaderPart, TitlePart, EmptyPart, SubjectPart, PlayingStripPart, SeparatorPart, NotePart, RowPart, SongPart, ProgressPart, LetterPart, LetterFooterPart, BubblePart, VolumePart, ToastPart>;

enum class Layer : std::uint8_t {
    Content,
    Header,
    Bubble,
    Volume,
    Toast,
};

class Scene {
public:
    explicit Scene(Covers& covers);

    void reset(lv_obj_t* screen);
    void begin();
    const std::vector<lv_obj_t*>& place(Layer layer, Part part);
    void end();

private:
    struct Slot {
        Part part;
        std::vector<lv_obj_t*> objects;
        std::vector<const lv_image_dsc_t*> images;
    };

    struct Stack {
        lv_obj_t* root = nullptr;
        std::vector<Slot> slots;
        std::size_t used = 0;
    };

    [[nodiscard]] Slot build(lv_obj_t* root, Part part);
    static void remove(const Slot& slot);

    Covers& covers_;
    std::array<Stack, 5> stacks_;
};

}
