#include <SDL2/SDL.h>

#include <cstdint>
#include <cstdio>
#include <format>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <vector>

#include "core/held_keys.hpp"
#include "core/key.hpp"
#include "remote/serial_port.hpp"
#include "simulator/keymap.hpp"

namespace {

constexpr const char* default_port = "/dev/ttyUSB0";
constexpr int window_width = 360;
constexpr int window_height = 120;
constexpr int wait_ms = 20;
constexpr std::uint32_t keep_alive_ms = 250;
constexpr std::uint8_t background = 64;

using Window = std::unique_ptr<SDL_Window, void (*)(SDL_Window*)>;

[[nodiscard]] std::vector<std::string> messages_for(const SDL_Event& event, core::HeldKeys& keys)
{
    if (event.type == SDL_QUIT || (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
        return keys.release_all();
    }
    if ((event.type != SDL_KEYDOWN && event.type != SDL_KEYUP) || event.key.repeat != 0) {
        return {};
    }
    const std::optional<core::Key> key = simulator::to_key(event.key.keysym.sym);
    if (!key) {
        return {};
    }
    if (std::optional<std::string> message = keys.set(*key, event.type == SDL_KEYDOWN)) {
        return {*message};
    }
    return {};
}

[[nodiscard]] bool paint(SDL_Window* window)
{
    SDL_Surface* surface = SDL_GetWindowSurface(window);
    if (surface == nullptr) {
        return false;
    }
    return SDL_FillRect(surface, nullptr, SDL_MapRGB(surface->format, background, background, background)) == 0 && SDL_UpdateWindowSurface(window) == 0;
}

[[nodiscard]] int run(remote::SerialPort& port, const char* path)
{
    const std::string title = std::format("MP3 remote - {}", path);
    const Window window{SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, window_width, window_height, SDL_WINDOW_SHOWN), SDL_DestroyWindow};
    if (!window || !paint(window.get())) {
        std::println(stderr, "{}", SDL_GetError());
        return 1;
    }
    core::HeldKeys keys;
    std::uint32_t last_keep_alive = SDL_GetTicks();
    while (true) {
        SDL_Event event;
        if (SDL_WaitEventTimeout(&event, wait_ms) != 0) {
            for (const std::string& message : messages_for(event, keys)) {
                if (!port.write(message)) {
                    std::println(stderr, "{}: connection lost", path);
                    return 1;
                }
            }
            if (event.type == SDL_QUIT) {
                return 0;
            }
            if (event.type == SDL_WINDOWEVENT && (event.window.event == SDL_WINDOWEVENT_EXPOSED || event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) && !paint(window.get())) {
                std::println(stderr, "{}", SDL_GetError());
                return 1;
            }
        }
        const std::uint32_t now = SDL_GetTicks();
        if (keys.any() && now - last_keep_alive >= keep_alive_ms) {
            last_keep_alive = now;
            if (!port.write(core::to_keep_alive())) {
                std::println(stderr, "{}: connection lost", path);
                return 1;
            }
        }
        const auto lines = port.read_lines();
        if (!lines) {
            std::println(stderr, "{}: connection lost", path);
            return 1;
        }
        for (const std::string& line : *lines) {
            std::fwrite(line.data(), 1, line.size(), stdout);
        }
        std::fflush(stdout);
    }
}

}

int main(int argc, char* argv[])
{
    const char* path = argc > 1 ? argv[1] : default_port;
    auto port = remote::SerialPort::open(path);
    if (!port) {
        std::println(stderr, "{}: {}", path, port.error().message());
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::println(stderr, "{}", SDL_GetError());
        return 1;
    }
    const int status = run(*port, path);
    SDL_Quit();
    return status;
}
