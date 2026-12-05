#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace platform {

inline constexpr std::size_t largest_decoded_frame = 2304;

struct DecodedFrame {
    std::uint32_t sample_rate;
    std::uint8_t channels;
    std::size_t samples;
};

class Mp3Decoder {
public:
    virtual ~Mp3Decoder() = default;
    virtual std::optional<DecodedFrame> decode(std::span<const std::uint8_t> frame, std::span<std::int16_t> out) = 0;
};

}
