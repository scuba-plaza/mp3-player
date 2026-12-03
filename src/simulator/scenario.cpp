#include "simulator/scenario.hpp"

#include <lvgl.h>

#include <array>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <print>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "core/app.hpp"
#include "core/key.hpp"
#include "core/key_recognizer.hpp"
#include "core/library.hpp"
#include "core/player.hpp"
#include "core/protocol.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_bluetooth.hpp"
#include "platform/fake_clock.hpp"
#include "platform/folder_card.hpp"
#include "platform/memory_storage.hpp"
#include "simulator/png.hpp"
#include "ui/covers.hpp"
#include "ui/render.hpp"

namespace simulator {
namespace {

constexpr std::int32_t width = 240;
constexpr std::int32_t height = 280;
constexpr std::uint32_t step_ms = 25;
constexpr std::uint32_t tap_ms = 60;
constexpr std::uint32_t settle_ms = 100;
constexpr std::uint32_t long_ms = 700;

const platform::FakeClock* active_clock = nullptr;
std::array<std::uint8_t, static_cast<std::size_t>(width) * 40 * 2> draw_buffer{};

std::uint32_t fake_tick()
{
    return active_clock == nullptr ? 0 : active_clock->now_ms();
}

void no_flush(lv_display_t* display, const lv_area_t*, std::uint8_t*)
{
    lv_display_flush_ready(display);
}

std::optional<core::Key> key_named(std::string_view name)
{
    for (const core::Key key : core::all_keys) {
        if (core::key_name(key) == name) {
            return key;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> number(std::string_view text)
{
    std::uint32_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

class Scenario {
public:
    explicit Scenario(const std::string& card_path)
        : card_{card_path}
        , audio_{clock_, [this](core::TrackId track) {
            return library_ ? library_->track(static_cast<std::uint16_t>(track)).length_ms : 0U;
        }}
        , player_{audio_, clock_}
        , bluetooth_{clock_, {"Aria Buds 2", "Car speaker", "Kitchen speaker"}, "Aria Buds 2", {"Aria Buds 2", "Car speaker", "Desk headset"}, {"Desk headset"}}
        , app_{player_, clock_, storage_, bluetooth_, [this, card_path]() {
            std::expected<core::Library, core::LibraryError> opened = core::Library::open(card_);
            library_.reset();
            if (opened) {
                library_.emplace(*opened);
            }
            return core::Card{std::filesystem::is_directory(card_path), std::move(opened)};
        }}
        , covers_{[this]() { return library_ ? &*library_ : nullptr; }}
        , renderer_{lv_screen_active(), covers_}
    {
        active_clock = &clock_;
    }

    Scenario(const Scenario&) = delete;
    Scenario& operator=(const Scenario&) = delete;

    ~Scenario()
    {
        active_clock = nullptr;
    }

    bool step(std::string_view word)
    {
        if (word == "load") {
            app_.load();
            return true;
        }
        const std::size_t colon = word.find(':');
        const std::string_view head = word.substr(0, colon);
        const std::string_view rest = colon == std::string_view::npos ? std::string_view{} : word.substr(colon + 1);
        if (colon == std::string_view::npos) {
            if (const auto key = key_named(head)) {
                hold(*key, tap_ms);
                return true;
            }
            return false;
        }
        if (head == "long") {
            if (const auto key = key_named(rest)) {
                hold(*key, long_ms);
                return true;
            }
            return false;
        }
        if (head == "hold") {
            const std::size_t at = rest.find(':');
            const auto key = key_named(rest.substr(0, at));
            const auto ms = at == std::string_view::npos ? std::nullopt : number(rest.substr(at + 1));
            if (key && ms) {
                hold(*key, *ms, false);
                return true;
            }
            return false;
        }
        if (head == "press") {
            if (const auto key = key_named(rest)) {
                keys_.press(*key, clock_.now_ms());
                return true;
            }
            return false;
        }
        if (head == "wait") {
            if (const auto ms = number(rest)) {
                pass(*ms);
                return true;
            }
            return false;
        }
        if (head == "battery") {
            if (const auto percent = number(rest)) {
                app_.set_battery(static_cast<std::uint8_t>(*percent));
                pass(settle_ms);
                return true;
            }
            return false;
        }
        if (head == "headphones" && rest == "off") {
            bluetooth_.disconnect();
            pass(settle_ms);
            return true;
        }
        return false;
    }

    bool shoot(const std::string& path)
    {
        renderer_.render(app_.view());
        lv_draw_buf_t* buffer = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
        if (buffer == nullptr) {
            return false;
        }
        std::vector<std::uint8_t> rgb;
        rgb.reserve(static_cast<std::size_t>(width) * height * 3);
        for (std::int32_t y = 0; y < height; ++y) {
            const std::uint8_t* row = buffer->data + static_cast<std::size_t>(y) * buffer->header.stride;
            for (std::int32_t x = 0; x < width; ++x) {
                const std::uint8_t* pixel = row + static_cast<std::size_t>(x) * 3;
                rgb.insert(rgb.end(), {pixel[2], pixel[1], pixel[0]});
            }
        }
        lv_draw_buf_destroy(buffer);
        return write_png(path, width, height, rgb);
    }

private:
    void pass(std::uint32_t ms)
    {
        for (std::uint32_t done = 0; done < ms; done += step_ms) {
            clock_.advance(step_ms);
            feed();
            app_.tick();
        }
    }

    void hold(core::Key key, std::uint32_t ms, bool settle = true)
    {
        keys_.press(key, clock_.now_ms());
        pass(ms);
        keys_.release(key, clock_.now_ms());
        feed();
        if (settle) {
            pass(settle_ms);
        }
    }

    void feed()
    {
        for (const core::KeyEvent event : keys_.take(clock_.now_ms())) {
            app_.handle(event);
        }
    }

    platform::FakeClock clock_;
    platform::FolderCard card_;
    std::optional<core::Library> library_;
    platform::FakeAudio audio_;
    core::Player player_;
    platform::MemoryStorage storage_;
    platform::FakeBluetooth bluetooth_;
    core::App app_;
    ui::Covers covers_;
    ui::Renderer renderer_;
    core::KeyRecognizer keys_;
};

}

int run_scenarios(const char* script, const char* out_dir)
{
    std::ifstream in{script};
    if (!in) {
        std::println(stderr, "{}: cannot read", script);
        return 1;
    }
    lv_init();
    lv_tick_set_cb(fake_tick);
    lv_display_t* display = lv_display_create(width, height);
    lv_display_set_buffers(display, draw_buffer.data(), nullptr, draw_buffer.size(), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, no_flush);
    std::filesystem::create_directories(out_dir);

    int failures = 0;
    std::string line;
    int line_number = 0;
    while (std::getline(in, line)) {
        ++line_number;
        std::istringstream words{line};
        std::string name;
        if (!(words >> name) || name.starts_with('#')) {
            continue;
        }
        std::string card = "fixtures/card";
        std::vector<std::string> steps;
        bool load = true;
        for (std::string word; words >> word;) {
            if (word.starts_with("card=")) {
                card = word.substr(5);
            }
            else if (word == "noload") {
                load = false;
            }
            else {
                steps.push_back(word);
            }
        }
        Scenario scenario{card};
        if (load) {
            scenario.step("load");
        }
        bool ok = true;
        for (const std::string& word : steps) {
            if (!scenario.step(word)) {
                std::println(stderr, "{}:{}: {}: unknown step {}", script, line_number, name, word);
                ok = false;
                break;
            }
        }
        if (ok && !scenario.shoot(std::string{out_dir} + "/" + name + ".png")) {
            std::println(stderr, "{}: snapshot failed", name);
            ok = false;
        }
        failures += ok ? 0 : 1;
    }
    return failures == 0 ? 0 : 1;
}

}
