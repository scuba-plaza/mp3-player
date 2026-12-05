#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <Preferences.h>

#include "platform/storage.hpp"

namespace wrover {

class NvsStorage final : public platform::Storage {
public:
    bool write(std::string_view name, std::span<const std::uint8_t> data) override
    {
        Preferences preferences;
        if (!preferences.begin(space, false)) {
            return false;
        }
        return preferences.putBytes(std::string{name}.c_str(), data.data(), data.size()) == data.size();
    }

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(std::string_view name) const override
    {
        Preferences preferences;
        const std::string key{name};
        if (!preferences.begin(space, true) || !preferences.isKey(key.c_str())) {
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes(preferences.getBytesLength(key.c_str()));
        if (preferences.getBytes(key.c_str(), bytes.data(), bytes.size()) != bytes.size()) {
            return std::nullopt;
        }
        return bytes;
    }

private:
    static constexpr const char* space = "pocket";
};

}
