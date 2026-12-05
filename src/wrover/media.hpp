#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <Arduino.h>
#include <FS.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "core/headphones.hpp"
#include "core/library.hpp"
#include "core/media_gate.hpp"
#include "core/player.hpp"
#include "core/radio_hub.hpp"
#include "core/remote.hpp"
#include "core/streamer.hpp"
#include "platform/clock.hpp"
#include "wrover/a2dp_radio.hpp"
#include "wrover/fs_music_files.hpp"
#include "wrover/helix_decoder.hpp"
#include "wrover/nvs_storage.hpp"

namespace wrover {

class Media {
public:
    Media(const platform::Clock& clock, fs::FS& music, const std::optional<core::Library>& library)
        : files_{music}
        , streamer_{files_, decoder_, clock, [&library](core::TrackId track) { return find(library, track); }, buffer_frames}
        , headphones_{radio_, clock, storage_}
        , gate_{radio_, clock}
    {
    }

    [[nodiscard]] platform::Audio& audio()
    {
        return streamer_;
    }

    [[nodiscard]] platform::Bluetooth& bluetooth()
    {
        return headphones_;
    }

    void begin(core::Player& player)
    {
        volume_.emplace(player, streamer_, radio_);
        hub_.emplace(headphones_, gate_, *volume_, player);
        xTaskCreatePinnedToCore(decode, "audio", decoder_stack, &streamer_, decoder_priority, nullptr, decoder_core);
        if (!radio_.begin(device_name, streamer_.pcm())) {
            Serial.println("bluetooth failed to start");
        }
    }

    void poll()
    {
        if (!hub_) {
            return;
        }
        while (const std::optional<platform::RadioEvent> event = radio_.next()) {
            if (event->type == platform::RadioEvent::Type::Ready) {
                Serial.printf("bluetooth ready, internal heap %u bytes, largest block %u\n",
                    static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                    static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
            }
            hub_->handle(*event);
        }
        hub_->poll();
    }

    void end()
    {
        if (!hub_) {
            return;
        }
        headphones_.shut_down();
        delay(farewell_ms);
        radio_.end();
        hub_.reset();
    }

private:
    static constexpr const char* device_name = "Pocket Player";
    static constexpr std::size_t buffer_frames = 32 * 1024;
    static constexpr std::size_t comfortable_frames = core::output_rate / 4;
    static constexpr std::uint32_t decoder_stack = 8 * 1024;
    static constexpr UBaseType_t decoder_priority = 5;
    static constexpr BaseType_t decoder_core = 1;
    static constexpr std::uint32_t idle_ms = 5;
    static constexpr std::uint32_t farewell_ms = 300;
    static constexpr unsigned busy_limit = 64;

    [[nodiscard]] static std::optional<core::TrackFile> find(const std::optional<core::Library>& library, core::TrackId track)
    {
        if (!library) {
            return std::nullopt;
        }
        const core::Track record = library->track(static_cast<std::uint16_t>(track));
        const std::string file = library->text(record.file);
        if (file.empty()) {
            return std::nullopt;
        }
        return core::TrackFile{"/" + file, record.length_ms};
    }

    static void decode(void* argument)
    {
        core::Streamer& streamer = *static_cast<core::Streamer*>(argument);
        unsigned busy = 0;
        for (;;) {
            const bool worked = streamer.pump();
            if (!worked || streamer.pcm().buffered_frames() >= comfortable_frames || ++busy >= busy_limit) {
                vTaskDelay(pdMS_TO_TICKS(idle_ms));
                busy = 0;
            }
        }
    }

    FsMusicFiles files_;
    HelixDecoder decoder_;
    core::Streamer streamer_;
    NvsStorage storage_;
    A2dpRadio radio_;
    core::Headphones headphones_;
    core::MediaGate gate_;
    std::optional<core::VolumeSync> volume_;
    std::optional<core::RadioHub> hub_;
};

}
