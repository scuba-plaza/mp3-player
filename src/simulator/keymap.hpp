#pragma once

#include <optional>

#include <SDL2/SDL.h>

#include "core/key.hpp"

namespace simulator {

[[nodiscard]] inline std::optional<core::Key> to_key(SDL_Keycode code)
{
    switch (code) {
    case SDLK_UP:
        return core::Key::Up;
    case SDLK_DOWN:
        return core::Key::Down;
    case SDLK_LEFT:
        return core::Key::Left;
    case SDLK_RIGHT:
        return core::Key::Right;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        return core::Key::Center;
    case SDLK_BACKSPACE:
    case SDLK_ESCAPE:
        return core::Key::Back;
    case SDLK_c:
    case SDLK_MENU:
        return core::Key::Context;
    case SDLK_EQUALS:
    case SDLK_PLUS:
    case SDLK_KP_PLUS:
        return core::Key::VolumeUp;
    case SDLK_MINUS:
    case SDLK_KP_MINUS:
        return core::Key::VolumeDown;
    case SDLK_p:
        return core::Key::Power;
    default:
        return std::nullopt;
    }
}

}
