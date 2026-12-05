#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <FS.h>

#include "platform/music_files.hpp"

namespace wrover {

class FsMusicFile final : public platform::MusicFile {
public:
    explicit FsMusicFile(File handle)
        : handle_{std::move(handle)}
    {
    }

    [[nodiscard]] std::uint32_t size() const override
    {
        return static_cast<std::uint32_t>(handle_.size());
    }

    std::size_t read(std::uint32_t offset, std::span<std::uint8_t> out) override
    {
        if (handle_.position() != offset && !handle_.seek(offset)) {
            return 0;
        }
        return handle_.read(out.data(), out.size());
    }

private:
    File handle_;
};

class FsMusicFiles final : public platform::MusicFiles {
public:
    explicit FsMusicFiles(fs::FS& card)
        : card_{card}
    {
    }

    [[nodiscard]] std::unique_ptr<platform::MusicFile> open(std::string_view path) override
    {
        File handle = card_.open(std::string{path}.c_str(), "r");
        if (!handle || handle.isDirectory()) {
            return nullptr;
        }
        return std::make_unique<FsMusicFile>(std::move(handle));
    }

private:
    fs::FS& card_;
};

}
