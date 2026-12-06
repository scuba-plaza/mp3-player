#pragma once

#include <cstdint>
#include <optional>

#include "core/player.hpp"
#include "core/streamer.hpp"
#include "platform/radio.hpp"

namespace core {

class VolumeSync {
public:
    static constexpr std::uint32_t loudest_level = 127;

    VolumeSync(Player& player, Streamer& streamer, platform::RemoteVolume& remote)
        : player_{player}
        , streamer_{streamer}
        , remote_{remote}
    {
    }

    void supported()
    {
        supported_ = true;
        confirmed_ = false;
        agreed_.reset();
    }

    void confirmed()
    {
        if (!supported_) {
            return;
        }
        confirmed_ = true;
        streamer_.set_headphone_volume(true);
    }

    void changed(std::uint8_t level)
    {
        if (!confirmed_) {
            return;
        }
        const auto percent = static_cast<std::uint8_t>((std::uint32_t{level} * 100 + loudest_level / 2) / loudest_level);
        agreed_ = percent;
        player_.volume_from_headphones(percent);
    }

    void reset()
    {
        supported_ = false;
        confirmed_ = false;
        agreed_.reset();
        streamer_.set_headphone_volume(false);
    }

    void poll()
    {
        if (!supported_ || agreed_ == player_.volume()) {
            return;
        }
        agreed_ = player_.volume();
        remote_.send_volume(static_cast<std::uint8_t>((std::uint32_t{*agreed_} * loudest_level + 50) / 100));
    }

private:
    Player& player_;
    Streamer& streamer_;
    platform::RemoteVolume& remote_;
    std::optional<std::uint8_t> agreed_;
    bool supported_ = false;
    bool confirmed_ = false;
};

inline void press(Player& player, platform::RemoteButton button)
{
    switch (button) {
    case platform::RemoteButton::Play:
        if (player.state() == PlayState::Paused) {
            player.toggle();
        }
        break;
    case platform::RemoteButton::Pause:
        if (player.state() == PlayState::Playing) {
            player.toggle();
        }
        break;
    case platform::RemoteButton::Next:
        player.next();
        break;
    case platform::RemoteButton::Previous:
        player.previous();
        break;
    }
}

}
