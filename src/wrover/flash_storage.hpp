#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <LittleFS.h>

#include "platform/storage.hpp"

namespace wrover {

class FlashStorage final : public platform::Storage {
public:
    bool write(std::string_view name, std::span<const std::uint8_t> data) override
    {
        if (!LittleFS.exists(folder) && !LittleFS.mkdir(folder)) {
            return false;
        }
        File handle = LittleFS.open(path(name).c_str(), "w");
        if (!handle) {
            return false;
        }
        return handle.write(data.data(), data.size()) == data.size();
    }

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(std::string_view name) const override
    {
        File handle = LittleFS.open(path(name).c_str(), "r");
        if (!handle) {
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes(handle.size());
        if (handle.read(bytes.data(), bytes.size()) != bytes.size()) {
            return std::nullopt;
        }
        return bytes;
    }

private:
    static constexpr const char* folder = "/STATE";

    [[nodiscard]] static std::string path(std::string_view name)
    {
        return std::string{folder} + "/" + std::string{name};
    }
};

}
