#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include <SD.h>
#include <SPI.h>

#include "platform/cached_card.hpp"
#include "platform/card.hpp"
#include "platform/open_files.hpp"
#include "wrover/pins.hpp"

namespace wrover {

class SdCard final : public platform::Card {
public:
    bool mount()
    {
        cache_.clear();
        SD.end();
        mounted_ = bus_.begin(pins::sd_sclk, pins::sd_miso, pins::sd_mosi, pins::sd_cs) && SD.begin(static_cast<std::uint8_t>(pins::sd_cs), bus_, frequency, mount_point, max_files);
        return mounted_;
    }

    [[nodiscard]] bool mounted() const
    {
        return mounted_;
    }

    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        return mounted_ && cache_.read(file, offset, out);
    }

private:
    static constexpr std::uint32_t frequency = 20'000'000;
    static constexpr const char* mount_point = "/sd";
    static constexpr std::size_t cached_files = 10;
    static constexpr std::uint8_t max_files = cached_files + 2;
    static constexpr std::size_t block_bytes = 4096;
    static constexpr std::size_t block_count = 128;

    SPIClass bus_{HSPI};
    platform::OpenFiles files_{mount_point, cached_files};
    platform::CachedCard cache_{files_, block_bytes, block_count};
    bool mounted_ = false;
};

}
