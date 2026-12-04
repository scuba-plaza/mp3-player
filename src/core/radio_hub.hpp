#pragma once

#include <algorithm>
#include <string_view>

#include "core/headphones.hpp"
#include "core/media_gate.hpp"
#include "core/player.hpp"
#include "core/remote.hpp"
#include "platform/radio.hpp"

namespace core {

class RadioHub {
public:
    RadioHub(Headphones& headphones, MediaGate& gate, VolumeSync& volume, Player& player)
        : headphones_{headphones}
        , gate_{gate}
        , volume_{volume}
        , player_{player}
    {
    }

    void handle(const platform::RadioEvent& event)
    {
        using Type = platform::RadioEvent::Type;
        const std::string_view name{event.name.begin(), std::ranges::find(event.name, '\0')};
        switch (event.type) {
        case Type::Ready:
            headphones_.ready();
            break;
        case Type::Discovered:
            headphones_.discovered(event.address, name, event.class_of_device);
            break;
        case Type::Named:
            headphones_.named(event.address, name);
            break;
        case Type::InquiryStopped:
            headphones_.inquiry_stopped();
            break;
        case Type::Called:
            headphones_.called(event.address);
            break;
        case Type::Linked:
            headphones_.linked(event.address);
            break;
        case Type::Unlinked:
            headphones_.unlinked(event.address, event.lost);
            if (!headphones_.connected()) {
                gate_.reset();
                volume_.reset();
            }
            break;
        case Type::ConfirmRequested:
            headphones_.confirm_requested(event.address);
            break;
        case Type::PinRequested:
            headphones_.pin_requested(event.address);
            break;
        case Type::MediaAcknowledged:
            gate_.acknowledged(event.command, event.ok);
            break;
        case Type::StreamStopped:
            gate_.stream_stopped();
            break;
        case Type::VolumeSupported:
            volume_.supported();
            break;
        case Type::VolumeConfirmed:
            volume_.confirmed();
            break;
        case Type::VolumeChanged:
            volume_.changed(event.level);
            break;
        case Type::VolumeLost:
            volume_.reset();
            break;
        case Type::Button:
            if (headphones_.connected()) {
                press(player_, event.button);
            }
            break;
        }
    }

    void poll()
    {
        headphones_.poll();
        const bool linked = headphones_.connected().has_value();
        gate_.update(linked, player_.state() == PlayState::Playing);
        volume_.poll();
    }

private:
    Headphones& headphones_;
    MediaGate& gate_;
    VolumeSync& volume_;
    Player& player_;
};

}
