#pragma once

#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "platform/card.hpp"

namespace platform {

class FolderCard final : public Card {
public:
    explicit FolderCard(std::string root)
        : root_{std::move(root)}
    {
    }

    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        const std::string path = root_ + "/" + std::string{file};
        const std::unique_ptr<std::FILE, int (*)(std::FILE*)> handle{std::fopen(path.c_str(), "rb"), std::fclose};
        if (!handle || std::fseek(handle.get(), static_cast<long>(offset), SEEK_SET) != 0) {
            return false;
        }
        return std::fread(out.data(), 1, out.size(), handle.get()) == out.size();
    }

private:
    std::string root_;
};

}
