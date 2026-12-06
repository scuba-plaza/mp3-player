#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/key.hpp"
#include "core/protocol.hpp"

namespace core {

class HeldKeys {
public:
    [[nodiscard]] std::optional<std::string> set(Key key, bool down)
    {
        bool& held = held_[static_cast<std::size_t>(key)];
        if (held == down) {
            return std::nullopt;
        }
        held = down;
        return to_remote({key, down});
    }

    [[nodiscard]] bool any() const
    {
        return std::ranges::any_of(held_, [](bool held) { return held; });
    }

    [[nodiscard]] std::vector<std::string> release_all()
    {
        std::vector<std::string> messages;
        for (const Key key : all_keys) {
            if (std::optional<std::string> message = set(key, false)) {
                messages.push_back(std::move(*message));
            }
        }
        return messages;
    }

private:
    std::array<bool, all_keys.size()> held_{};
};

}
