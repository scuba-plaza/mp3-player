#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "platform/storage.hpp"

namespace platform {

class FolderStorage final : public Storage {
public:
    explicit FolderStorage(std::filesystem::path root)
        : root_{std::move(root)}
    {
    }

    bool write(std::string_view name, std::span<const std::uint8_t> data) override
    {
        std::error_code error;
        std::filesystem::create_directories(root_, error);
        std::ofstream file{root_ / std::string{name}, std::ios::binary | std::ios::trunc};
        const std::string bytes(data.begin(), data.end());
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        return file.good();
    }

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(std::string_view name) const override
    {
        std::ifstream file{root_ / std::string{name}, std::ios::binary};
        if (!file) {
            return std::nullopt;
        }
        return std::vector<std::uint8_t>{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    }

private:
    std::filesystem::path root_;
};

}
