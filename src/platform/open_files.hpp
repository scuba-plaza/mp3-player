#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

#include "platform/file_descriptor.hpp"
#include "platform/files.hpp"

namespace platform {

class OpenFiles final : public Files {
public:
    OpenFiles(std::string root, std::size_t capacity)
        : root_{std::move(root)}
        , capacity_{capacity}
    {
    }

    [[nodiscard]] std::optional<std::size_t> read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) override
    {
        const int fd = open(file);
        if (fd < 0) {
            return std::nullopt;
        }
        if (::lseek(fd, static_cast<off_t>(offset), SEEK_SET) < 0) {
            entries_.pop_front();
            return std::nullopt;
        }
        std::size_t count = 0;
        while (count < out.size()) {
            const std::span<std::uint8_t> rest = out.subspan(count);
            const ssize_t got = ::read(fd, rest.data(), rest.size());
            if (got < 0) {
                entries_.pop_front();
                return std::nullopt;
            }
            if (got == 0) {
                break;
            }
            count += static_cast<std::size_t>(got);
        }
        return count;
    }

    void close() override
    {
        entries_.clear();
    }

private:
    struct Entry {
        std::string name;
        FileDescriptor file;
    };

    [[nodiscard]] int open(std::string_view file)
    {
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->name == file) {
                entries_.splice(entries_.begin(), entries_, it);
                return entries_.front().file.get();
            }
        }
        if (entries_.size() >= capacity_) {
            entries_.pop_back();
        }
        const std::string path = root_ + "/" + std::string{file};
        FileDescriptor opened{::open(path.c_str(), O_RDONLY)};
        if (opened.get() < 0) {
            return -1;
        }
        entries_.push_front(Entry{std::string{file}, std::move(opened)});
        return entries_.front().file.get();
    }

    std::string root_;
    std::size_t capacity_;
    std::list<Entry> entries_;
};

}
