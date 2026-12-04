#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace platform {

class MusicFile {
public:
    virtual ~MusicFile() = default;
    [[nodiscard]] virtual std::uint32_t size() const = 0;
    virtual std::size_t read(std::uint32_t offset, std::span<std::uint8_t> out) = 0;
};

class MusicFiles {
public:
    virtual ~MusicFiles() = default;
    [[nodiscard]] virtual std::unique_ptr<MusicFile> open(std::string_view path) = 0;
};

}
