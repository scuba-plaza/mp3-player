#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/storage.hpp"

namespace platform {

class MemoryStorage final : public Storage {
public:
    bool write(std::string_view name, std::span<const std::uint8_t> data) override
    {
        files_[std::string{name}] = {data.begin(), data.end()};
        return true;
    }

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(std::string_view name) const override
    {
        const auto found = files_.find(std::string{name});
        if (found == files_.end()) {
            return std::nullopt;
        }
        return found->second;
    }

private:
    std::map<std::string, std::vector<std::uint8_t>> files_;
};

}
