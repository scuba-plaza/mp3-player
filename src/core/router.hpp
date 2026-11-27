#pragma once

#include <cstdint>

#include "core/key.hpp"

namespace core {

enum class Screen : std::uint8_t {
    Browsing,
    NowPlaying,
    MenuPage,
    LetterJump,
    ScreenOff,
    Message,
};

enum class Command : std::uint8_t {
    None,
    RowUp,
    RowDown,
    FastScrollUp,
    FastScrollDown,
    FastScrollEnd,
    OpenLetterJump,
    OpenDetails,
    Activate,
    OpenContextMenu,
    CloseMenu,
    Back,
    MainMenu,
    LetterUp,
    LetterDown,
    LetterLeft,
    LetterRight,
    PlayPause,
    PreviousTrack,
    NextTrack,
    SeekBack,
    SeekForward,
    SeekEnd,
    VolumeUp,
    VolumeDown,
    ToggleScreen,
    PowerOff,
};

namespace detail {

[[nodiscard]] constexpr bool held(Press press)
{
    return press == Press::Long || press == Press::Repeat;
}

[[nodiscard]] constexpr bool steps(Press press)
{
    return press == Press::Short || held(press);
}

[[nodiscard]] constexpr Command vertical(Screen screen, Press press, bool up)
{
    switch (screen) {
    case Screen::Browsing:
        if (press == Press::Short) {
            return up ? Command::RowUp : Command::RowDown;
        }
        if (held(press)) {
            return up ? Command::FastScrollUp : Command::FastScrollDown;
        }
        return Command::FastScrollEnd;
    case Screen::NowPlaying:
        if (steps(press)) {
            return up ? Command::VolumeUp : Command::VolumeDown;
        }
        return Command::None;
    case Screen::MenuPage:
        if (steps(press)) {
            return up ? Command::RowUp : Command::RowDown;
        }
        return Command::None;
    case Screen::LetterJump:
        if (steps(press)) {
            return up ? Command::LetterUp : Command::LetterDown;
        }
        return Command::None;
    case Screen::ScreenOff:
    case Screen::Message:
        return Command::None;
    }
    return Command::None;
}

[[nodiscard]] constexpr Command horizontal(Screen screen, Press press, bool left)
{
    switch (screen) {
    case Screen::Browsing:
        if (press == Press::Short) {
            return left ? Command::OpenLetterJump : Command::OpenDetails;
        }
        return Command::None;
    case Screen::NowPlaying:
        if (press == Press::Short) {
            return left ? Command::PreviousTrack : Command::NextTrack;
        }
        if (held(press)) {
            return left ? Command::SeekBack : Command::SeekForward;
        }
        return Command::SeekEnd;
    case Screen::LetterJump:
        if (steps(press)) {
            return left ? Command::LetterLeft : Command::LetterRight;
        }
        return Command::None;
    case Screen::MenuPage:
    case Screen::ScreenOff:
    case Screen::Message:
        return Command::None;
    }
    return Command::None;
}

[[nodiscard]] constexpr Command center(Screen screen, Press press)
{
    if (press == Press::Short) {
        switch (screen) {
        case Screen::NowPlaying:
            return Command::PlayPause;
        case Screen::ScreenOff:
            return Command::None;
        case Screen::Browsing:
        case Screen::MenuPage:
        case Screen::LetterJump:
        case Screen::Message:
            return Command::Activate;
        }
    }
    if (press == Press::Long && (screen == Screen::Browsing || screen == Screen::NowPlaying)) {
        return Command::OpenContextMenu;
    }
    return Command::None;
}

[[nodiscard]] constexpr Command volume(Screen screen, Press press, bool up)
{
    if (screen == Screen::Message) {
        return Command::None;
    }
    if (screen == Screen::ScreenOff) {
        if (press == Press::Short) {
            return up ? Command::VolumeUp : Command::VolumeDown;
        }
        if (press == Press::Long) {
            return up ? Command::NextTrack : Command::PreviousTrack;
        }
        return Command::None;
    }
    if (steps(press)) {
        return up ? Command::VolumeUp : Command::VolumeDown;
    }
    return Command::None;
}

}

[[nodiscard]] constexpr Command route(Screen screen, KeyEvent event)
{
    const Press press = event.press;
    switch (event.key) {
    case Key::Up:
    case Key::Down:
        return detail::vertical(screen, press, event.key == Key::Up);
    case Key::Left:
    case Key::Right:
        return detail::horizontal(screen, press, event.key == Key::Left);
    case Key::Center:
        return detail::center(screen, press);
    case Key::Back:
        if (screen == Screen::ScreenOff || screen == Screen::Message) {
            return Command::None;
        }
        if (press == Press::Short) {
            return Command::Back;
        }
        return press == Press::Long ? Command::MainMenu : Command::None;
    case Key::Context:
        if (press != Press::Short || screen == Screen::ScreenOff || screen == Screen::Message) {
            return Command::None;
        }
        return screen == Screen::MenuPage ? Command::CloseMenu : Command::OpenContextMenu;
    case Key::VolumeUp:
    case Key::VolumeDown:
        return detail::volume(screen, press, event.key == Key::VolumeUp);
    case Key::Power:
        if (press == Press::Long) {
            return Command::PowerOff;
        }
        if (press == Press::Short && screen != Screen::Message) {
            return Command::ToggleScreen;
        }
        return Command::None;
    }
    return Command::None;
}

}
