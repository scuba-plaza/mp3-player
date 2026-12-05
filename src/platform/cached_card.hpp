#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/card.hpp"
#include "platform/files.hpp"

namespace platform {

class CachedCard final : public Card {
public:
    CachedCard(Files& files, std::size_t block_bytes, std::size_t block_count)
        : files_{files}
        , block_bytes_{block_bytes}
        , bytes_(block_bytes * block_count)
        , blocks_(block_count)
    {
    }

    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        if (out.size() > block_bytes_) {
            return files_.read(file, offset, out) == out.size();
        }
        while (!out.empty()) {
            const std::optional<std::span<const std::uint8_t>> block = load(file, static_cast<std::uint32_t>(offset / block_bytes_));
            const std::size_t start = offset % block_bytes_;
            if (!block || start >= block->size()) {
                return false;
            }
            const std::size_t count = std::min(out.size(), block->size() - start);
            std::ranges::copy(block->subspan(start, count), out.begin());
            out = out.subspan(count);
            offset += static_cast<std::uint32_t>(count);
        }
        return true;
    }

    void clear()
    {
        std::ranges::fill(blocks_, Block{});
        files_.close();
    }

private:
    struct Block {
        std::string file;
        std::uint32_t index = 0;
        std::size_t size = 0;
        std::uint64_t used = 0;
    };

    [[nodiscard]] std::optional<std::span<const std::uint8_t>> load(std::string_view file, std::uint32_t index) const
    {
        auto block = std::ranges::find_if(blocks_, [&](const Block& held) { return held.used != 0 && held.index == index && held.file == file; });
        const bool held = block != blocks_.end();
        if (!held) {
            block = std::ranges::min_element(blocks_, {}, &Block::used);
        }
        const std::span<std::uint8_t> bytes = std::span{bytes_}.subspan(static_cast<std::size_t>(block - blocks_.begin()) * block_bytes_, block_bytes_);
        if (!held) {
            block->used = 0;
            const std::optional<std::size_t> size = files_.read(file, static_cast<std::uint32_t>(index * block_bytes_), bytes);
            if (!size) {
                return std::nullopt;
            }
            block->file = file;
            block->index = index;
            block->size = *size;
        }
        block->used = ++clock_;
        return bytes.first(block->size);
    }

    Files& files_;
    std::size_t block_bytes_;
    mutable std::vector<std::uint8_t> bytes_;
    mutable std::vector<Block> blocks_;
    mutable std::uint64_t clock_ = 0;
};

}
