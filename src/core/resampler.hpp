#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/pcm_buffer.hpp"

namespace core {

class Resampler {
public:
    void reset()
    {
        pending_.clear();
        phase_ = 0;
        rate_ = 0;
    }

    void process(std::span<const std::int16_t> in, std::uint32_t rate, std::uint8_t channels, std::vector<std::int16_t>& out)
    {
        if (rate == 0 || channels == 0 || in.size() < channels) {
            return;
        }
        if (rate != rate_) {
            reset();
            rate_ = rate;
        }
        const std::size_t frames = in.size() / channels;
        if (rate == output_rate) {
            for (std::size_t i = 0; i < frames; ++i) {
                out.push_back(in[i * channels]);
                out.push_back(in[i * channels + channels - 1]);
            }
            return;
        }
        if (pending_.empty()) {
            pending_.push_back(in[0]);
            pending_.push_back(in[channels - 1]);
        }
        for (std::size_t i = 0; i < frames; ++i) {
            pending_.push_back(in[i * channels]);
            pending_.push_back(in[i * channels + channels - 1]);
        }
        const std::size_t held = pending_.size() / 2;
        const std::uint64_t step = (std::uint64_t{rate} << 32U) / output_rate;
        while ((phase_ >> 32U) + 3 < held) {
            const std::size_t first = static_cast<std::size_t>(phase_ >> 32U);
            const float t = static_cast<float>(phase_ & 0xFFFFFFFFU) / 4294967296.0F;
            out.push_back(interpolate(first, 0, t));
            out.push_back(interpolate(first, 1, t));
            phase_ += step;
        }
        const std::size_t spent = std::min(static_cast<std::size_t>(phase_ >> 32U), held);
        pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(2 * spent));
        phase_ -= std::uint64_t{spent} << 32U;
    }

private:
    [[nodiscard]] std::int16_t interpolate(std::size_t first, std::size_t channel, float t) const
    {
        const float a = pending_[2 * first + channel];
        const float b = pending_[2 * (first + 1) + channel];
        const float c = pending_[2 * (first + 2) + channel];
        const float d = pending_[2 * (first + 3) + channel];
        const float value = b + 0.5F * t * (c - a + t * (2.0F * a - 5.0F * b + 4.0F * c - d + t * (3.0F * (b - c) + d - a)));
        return static_cast<std::int16_t>(std::clamp(value, -32768.0F, 32767.0F));
    }

    std::vector<std::int16_t> pending_;
    std::uint64_t phase_ = 0;
    std::uint32_t rate_ = 0;
};

}
