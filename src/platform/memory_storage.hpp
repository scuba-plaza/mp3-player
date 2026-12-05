#pragma once

#include <cstddef>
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
        ++attempts_;
        if (failing_) {
            return false;
        }
        files_[std::string{name}] = {data.begin(), data.end()};
        ++writes_;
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

    [[nodiscard]] std::size_t writes() const
    {
        return writes_;
    }

    [[nodiscard]] std::size_t attempts() const
    {
        return attempts_;
    }

    void fail_writes(bool failing)
    {
        failing_ = failing;
    }

private:
    std::map<std::string, std::vector<std::uint8_t>> files_;
    std::size_t writes_ = 0;
    std::size_t attempts_ = 0;
    bool failing_ = false;
};

}
