#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace core {

class Bytes {
public:
    void u8(std::uint8_t v)
    {
        data_.push_back(v);
    }

    void text(const std::string& v)
    {
        const std::size_t size = std::min<std::size_t>(v.size(), 0xFFFF);
        data_.push_back(static_cast<std::uint8_t>(size));
        data_.push_back(static_cast<std::uint8_t>(size >> 8U));
        data_.insert(data_.end(), v.begin(), v.begin() + static_cast<std::ptrdiff_t>(size));
    }

    [[nodiscard]] const std::vector<std::uint8_t>& data() const
    {
        return data_;
    }

private:
    std::vector<std::uint8_t> data_;
};

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data)
        : data_{data}
    {
    }

    std::uint8_t u8()
    {
        if (at_ >= data_.size()) {
            ok_ = false;
            return 0;
        }
        return data_[at_++];
    }

    std::string text()
    {
        const std::size_t size = std::size_t{u8()} | (std::size_t{u8()} << 8U);
        if (!ok_ || data_.size() - at_ < size) {
            ok_ = false;
            return {};
        }
        std::string v(data_.begin() + static_cast<std::ptrdiff_t>(at_), data_.begin() + static_cast<std::ptrdiff_t>(at_ + size));
        at_ += size;
        return v;
    }

    [[nodiscard]] bool ok() const
    {
        return ok_;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

}
