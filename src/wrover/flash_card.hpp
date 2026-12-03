#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include <LittleFS.h>

#include "platform/card.hpp"

namespace wrover {

class FlashCard final : public platform::Card {
public:
    [[nodiscard]] bool mounted() const
    {
        return mounted_;
    }

    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        if (!mounted_) {
            return false;
        }
        File handle = LittleFS.open(("/" + std::string{file}).c_str(), "r");
        if (!handle || !handle.seek(offset)) {
            return false;
        }
        return handle.read(out.data(), out.size()) == out.size();
    }

private:
    bool mounted_ = LittleFS.begin(false);
};

}
