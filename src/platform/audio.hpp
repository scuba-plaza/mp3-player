#pragma once

#include <cstdint>

#include "core/track_id.hpp"

namespace platform {

class Audio {
public:
    virtual ~Audio() = default;
    virtual void load(core::TrackId track, std::uint32_t from_ms) = 0;
    virtual void resume() = 0;
    virtual void pause() = 0;
    [[nodiscard]] virtual std::uint32_t position_ms() const = 0;
    [[nodiscard]] virtual bool ended() const = 0;
    virtual void set_volume(std::uint8_t percent) = 0;
};

}
