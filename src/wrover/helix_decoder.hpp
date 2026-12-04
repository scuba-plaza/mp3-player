#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include <esp_heap_caps.h>
#include <mp3dec.h>

#include "core/mp3_frame.hpp"
#include "platform/mp3_decoder.hpp"
#include "wrover/memory.hpp"

namespace wrover {

class HelixDecoder final : public platform::Mp3Decoder {
public:
    HelixDecoder()
    {
        heap_caps_malloc_extmem_enable(largest_internal_block);
        handle_.reset(MP3InitDecoder());
        heap_caps_malloc_extmem_enable(memory::internal_below);
    }

    std::optional<platform::DecodedFrame> decode(std::span<const std::uint8_t> frame, std::span<std::int16_t> out) override
    {
        if (!handle_ || frame.size() > input_.size() || out.size() < platform::largest_decoded_frame) {
            return std::nullopt;
        }
        std::ranges::copy(frame, input_.begin());
        unsigned char* next = input_.data();
        int left = static_cast<int>(frame.size());
        if (MP3Decode(handle_.get(), &next, &left, out.data(), 0) != ERR_MP3_NONE) {
            return std::nullopt;
        }
        MP3FrameInfo info{};
        MP3GetLastFrameInfo(handle_.get(), &info);
        return platform::DecodedFrame{static_cast<std::uint32_t>(info.samprate), static_cast<std::uint8_t>(info.nChans), static_cast<std::size_t>(info.outputSamps)};
    }

private:
    static constexpr std::size_t largest_internal_block = 32 * 1024;

    std::unique_ptr<void, void (*)(HMP3Decoder)> handle_{nullptr, MP3FreeDecoder};
    std::array<unsigned char, core::largest_frame + 8> input_{};
};

}
