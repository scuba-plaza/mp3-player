#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
        const std::vector<std::uint8_t>* bytes = load(file);
        if (bytes == nullptr || offset > bytes->size() || out.size() > bytes->size() - offset) {
            return false;
        }
        std::ranges::copy(std::span{*bytes}.subspan(offset, out.size()), out.begin());
        return true;
    }

private:
    [[nodiscard]] const std::vector<std::uint8_t>* load(std::string_view file) const
    {
        const auto cached = files_.find(file);
        if (cached != files_.end()) {
            return &cached->second;
        }
        if (!mounted_) {
            return nullptr;
        }
        File handle = LittleFS.open(("/" + std::string{file}).c_str(), "r");
        if (!handle) {
            return nullptr;
        }
        std::vector<std::uint8_t> bytes(handle.size());
        if (handle.read(bytes.data(), bytes.size()) != bytes.size()) {
            return nullptr;
        }
        return &files_.emplace(file, std::move(bytes)).first->second;
    }

    bool mounted_ = LittleFS.begin(false);
    mutable std::map<std::string, std::vector<std::uint8_t>, std::less<>> files_;
};

}
