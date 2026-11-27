#include <SDL2/SDL.h>
#include <lvgl.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/key.hpp"
#include "core/key_recognizer.hpp"
#include "core/protocol.hpp"
#include "simulator/scenario.hpp"
#include "simulator/serial_port.hpp"
#include "core/app.hpp"
#include "core/library.hpp"
#include "core/player.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_bluetooth.hpp"
#include "platform/folder_card.hpp"
#include "platform/folder_storage.hpp"
#include "simulator/lvgl_clock.hpp"
#include "ui/covers.hpp"
#include "ui/render.hpp"

namespace {

constexpr std::int32_t screen_width = 240;
constexpr std::int32_t screen_height = 280;
constexpr const char* default_port = "/dev/ttyACM0";
constexpr const char* default_card = "fixtures/card";
constexpr std::uint32_t redraw_ms = 250;
constexpr std::uint32_t power_off_delay_ms = 1000;
constexpr const char* state_folder = ".pio/simulator-state";

std::optional<simulator::SerialPort> open_port(const char* path)
{
    auto port = simulator::SerialPort::open(path);
    if (!port) {
        std::println(stderr, "{}: {}, using the keyboard only", path, port.error().message());
        return std::nullopt;
    }
    return std::move(*port);
}

void apply(core::KeyRecognizer& keys, core::Edge edge)
{
    if (edge.down) {
        keys.press(edge.key, lv_tick_get());
    }
    else {
        keys.release(edge.key, lv_tick_get());
    }
}

void forward_lines(std::optional<simulator::SerialPort>& port, const char* path, core::KeyRecognizer& keys)
{
    if (!port) {
        return;
    }
    const auto lines = port->read_lines();
    if (!lines) {
        std::println(stderr, "{}: connection lost", path);
        port.reset();
        return;
    }
    for (const std::string& line : *lines) {
        if (const auto edge = core::parse_line(line)) {
            apply(keys, *edge);
        }
    }
}

std::optional<core::Key> to_key(SDL_Keycode code)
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

struct Inputs {
    core::KeyRecognizer keys;
    std::vector<SDL_Keycode> debug;
};

int watch_keyboard(void* data, SDL_Event* event)
{
    if ((event->type != SDL_KEYDOWN && event->type != SDL_KEYUP) || event->key.repeat != 0) {
        return 0;
    }
    Inputs& inputs = *static_cast<Inputs*>(data);
    const SDL_Keycode code = event->key.keysym.sym;
    if (const std::optional<core::Key> key = to_key(code)) {
        apply(inputs.keys, {*key, event->type == SDL_KEYDOWN});
    }
    else if (event->type == SDL_KEYDOWN && (code == SDLK_h || code == SDLK_b)) {
        inputs.debug.push_back(code);
    }
    return 0;
}

}

int main(int argc, char* argv[])
{
    if (argc == 4 && std::string_view{argv[1]} == "--scenarios") {
        return simulator::run_scenarios(argv[2], argv[3]);
    }
    const char* path = argc > 1 ? argv[1] : default_port;
    const char* card_path = argc > 2 ? argv[2] : default_card;
    std::optional<simulator::SerialPort> port = open_port(path);

    lv_init();
    lv_sdl_window_create(screen_width, screen_height);
    Inputs inputs;
    core::KeyRecognizer& keys = inputs.keys;
    SDL_AddEventWatch(watch_keyboard, &inputs);

    const platform::FolderCard card{card_path};
    std::optional<core::Library> library;
    const simulator::LvglClock clock;
    platform::FakeAudio audio{clock, [&library](core::TrackId track) {
        return library ? library->track(static_cast<std::uint16_t>(track)).length_ms : 0U;
    }};
    core::Player player{audio, clock};
    platform::FolderStorage storage{state_folder};
    platform::FakeBluetooth bluetooth{clock, {"Aria Buds 2", "Car speaker", "Kitchen speaker"}, "Aria Buds 2", {"Aria Buds 2", "Car speaker", "Desk headset"}, {"Desk headset"}};
    std::uint8_t battery = 82;
    core::App app{player, clock, storage, bluetooth, [&]() {
        std::expected<core::Library, core::LibraryError> opened = core::Library::open(card);
        library.reset();
        if (opened) {
            library.emplace(*opened);
        }
        return core::Card{std::filesystem::is_directory(card_path), std::move(opened)};
    }};
    ui::Covers covers{[&library]() { return library ? &*library : nullptr; }};
    app.load();
    std::uint32_t off_at = 0;

    std::uint32_t drawn_at = 0;
    bool dirty = true;
    while (true) {
        forward_lines(port, path, keys);
        for (const core::KeyEvent event : keys.take(lv_tick_get())) {
            app.handle(event);
            dirty = true;
        }
        for (const SDL_Keycode code : inputs.debug) {
            if (code == SDLK_h) {
                bluetooth.disconnect();
            }
            else {
                battery = static_cast<std::uint8_t>(battery > 5 ? battery - 5 : 100);
                app.set_battery(battery);
            }
            dirty = true;
        }
        inputs.debug.clear();
        app.tick();
        if (app.powered_off()) {
            if (off_at == 0) {
                off_at = lv_tick_get();
            }
            else if (lv_tick_get() - off_at >= power_off_delay_ms) {
                return 0;
            }
        }
        if (dirty || lv_tick_get() - drawn_at >= redraw_ms) {
            ui::render(lv_screen_active(), app.view(), covers);
            drawn_at = lv_tick_get();
            dirty = false;
        }
        lv_timer_handler();
        lv_delay_ms(5);
    }
}
