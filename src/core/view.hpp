#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/icon.hpp"
#include "core/library.hpp"
#include "core/tint.hpp"

namespace core {

enum class RowSize : std::uint8_t {
    Small,
    Medium,
    Large,
};

enum class RowLook : std::uint8_t {
    Cover,
    Track,
    MainMenu,
    Menu,
    Choice,
    Details,
    Label,
    Device,
};

struct ViewRow {
    RowLook look = RowLook::Cover;
    std::string title;
    std::string detail;
    std::string trailing;
    std::uint8_t number = 0;
    bool selected = false;
    bool chevron = false;
    bool dimmed = false;
    std::optional<Color> tile;
    std::optional<std::uint16_t> cover;
    std::optional<Mosaic> mosaic;
    std::optional<Icon> icon;

    bool operator==(const ViewRow&) const = default;
};

enum class Layout : std::uint8_t {
    Message,
    MainMenu,
    List,
    Page,
    MenuPage,
    NowPlaying,
    LetterJump,
    Off,
};

struct Strip {
    std::string title;
    std::string kind;
    std::optional<std::uint16_t> cover;
    std::optional<Mosaic> mosaic;
    std::optional<Icon> icon;

    bool operator==(const Strip&) const = default;
};

struct Empty {
    std::string title;
    std::string body;
    std::optional<Icon> icon;

    bool operator==(const Empty&) const = default;
};

struct NowPlayingView {
    std::string title;
    std::string artist;
    std::string genre;
    std::string state;
    std::uint32_t position_ms = 0;
    std::uint32_t length_ms = 0;
    bool seeking = false;
    std::string mode;
    std::optional<std::uint16_t> cover;

    bool operator==(const NowPlayingView&) const = default;
};

struct LetterGridView {
    std::string list;
    std::size_t focus = 0;
    std::vector<bool> enabled;
    std::string count;
    std::vector<ViewRow> preview_rows;

    bool operator==(const LetterGridView&) const = default;
};

struct StatusView {
    std::string device;
    std::uint8_t battery = 82;
    bool connected = true;

    bool operator==(const StatusView&) const = default;
};

struct View {
    Layout layout = Layout::Message;
    StatusView status;
    Tinted tint = tinted(palette::neutral);
    std::string title;
    std::string position;
    std::optional<Strip> strip;
    std::optional<std::string> playing_strip;
    bool playing_strip_focused = false;
    std::optional<std::uint16_t> playing_cover;
    RowSize size = RowSize::Large;
    std::vector<ViewRow> rows;
    std::optional<std::size_t> focus;
    std::optional<std::size_t> group_at;
    std::string note;
    std::optional<Empty> empty;
    NowPlayingView now_playing;
    LetterGridView letters;
    std::optional<std::string> toast;
    std::optional<Icon> toast_icon;
    std::optional<std::uint8_t> volume;
    std::optional<char> bubble;

    bool operator==(const View&) const = default;
};

}
