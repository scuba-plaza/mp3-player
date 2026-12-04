#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/session.hpp"
#include "platform/bluetooth.hpp"
#include "platform/clock.hpp"
#include "platform/radio.hpp"
#include "platform/storage.hpp"

namespace core {

[[nodiscard]] constexpr bool is_audio_device(std::uint32_t class_of_device)
{
    constexpr std::uint32_t computer = 1;
    constexpr std::uint32_t phone = 2;
    constexpr std::uint32_t audio_video = 4;
    constexpr std::uint32_t rendering = 1U << 18U;
    const std::uint32_t major = (class_of_device >> 8U) & 0x1FU;
    return major == audio_video || ((class_of_device & rendering) != 0 && major != computer && major != phone);
}

class Headphones final : public platform::Bluetooth {
public:
    static constexpr const char* file = "BTDEVICES";
    static constexpr std::uint32_t attempt_ms = 12'000;
    static constexpr std::uint32_t retry_ms = 1'000;
    static constexpr std::uint32_t follow_up_ms = 4'000;
    static constexpr std::uint32_t closing_ms = 5'000;
    static constexpr std::uint32_t cancelling_ms = 3'000;
    static constexpr std::uint32_t inquiry_ms = 15'000;
    static constexpr std::uint32_t naming_ms = 6'000;
    static constexpr std::uint32_t held_off_ms = 30'000;
    static constexpr std::uint32_t give_up_ms = 20'000;
    static constexpr std::array<std::uint32_t, 2> reconnect_delays{2'000, 5'000};
    static constexpr std::size_t most_paired = 8;
    static constexpr std::size_t most_found = 16;
    static constexpr std::size_t longest_name = 48;

    Headphones(platform::Radio& radio, const platform::Clock& clock, platform::Storage& storage)
        : radio_{radio}
        , clock_{clock}
        , storage_{storage}
    {
        load();
    }

    [[nodiscard]] std::vector<std::string> paired() const override
    {
        return names(records_);
    }

    [[nodiscard]] std::vector<std::string> found() const override
    {
        if (!scanning_) {
            return {};
        }
        return names(found_);
    }

    [[nodiscard]] std::optional<std::string> connected() const override
    {
        if (link_ != Link::Up) {
            return std::nullopt;
        }
        const Device* device = known(records_, peer_);
        if (device == nullptr) {
            return std::nullopt;
        }
        return device->name;
    }

    void connect(const std::string& name) override
    {
        const Device* device = named_in(records_, name);
        if (device == nullptr) {
            device = named_in(found_, name);
        }
        if (device == nullptr || (link_ == Link::Up && peer_ == device->address)) {
            return;
        }
        wanted_ = Wanted{*device, clock_.now_ms(), 0};
        retry_.reset();
        held_.reset();
        if (link_ != Link::Down && peer_ != device->address) {
            close();
        }
    }

    void cancel() override
    {
        if (!wanted_) {
            return;
        }
        const platform::Address address = wanted_->device.address;
        wanted_.reset();
        hold_off(address, true);
        if (link_ == Link::Connecting && peer_ == address) {
            close();
        }
    }

    void disconnect() override
    {
        wanted_.reset();
        retry_.reset();
        if (link_ == Link::Up || link_ == Link::Connecting) {
            hold_off(peer_, false);
            close();
        }
    }

    void forget(const std::string& name) override
    {
        const Device* device = named_in(records_, name);
        if (device == nullptr) {
            return;
        }
        const platform::Address address = device->address;
        remove(address);
        if (wanted_ && wanted_->device.address == address) {
            wanted_.reset();
        }
        if (retry_ && retry_->address == address) {
            retry_.reset();
        }
        if (last_ == address) {
            last_.reset();
        }
        save();
        if (link_ == Link::Up || link_ == Link::Connecting) {
            if (peer_ == address) {
                close();
            }
        }
    }

    void scan(bool on) override
    {
        scanning_ = on;
        if (on) {
            found_.clear();
            nameless_.clear();
            asked_.reset();
        }
    }

    void ready()
    {
        ready_ = true;
        for (const platform::Address& address : radio_.bonded()) {
            if (known(records_, address) == nullptr) {
                radio_.forget(address);
            }
        }
        if (last_ && !wanted_ && known(records_, *last_) != nullptr) {
            retry_ = Retry{*last_, clock_.now_ms(), clock_.now_ms(), 0, 0, true};
        }
    }

    void discovered(const platform::Address& address, std::string_view name, std::uint32_t class_of_device)
    {
        if (!scanning_ || !is_audio_device(class_of_device) || known(records_, address) != nullptr || known(found_, address) != nullptr) {
            return;
        }
        if (!clean(name).empty()) {
            add_found(address, name);
        }
        else if (nameless_.size() < most_found && std::ranges::find(nameless_, address) == nameless_.end()) {
            nameless_.push_back(address);
        }
    }

    void named(const platform::Address& address, std::string_view name)
    {
        if (asked_ && asked_->address == address) {
            asked_.reset();
        }
        if (scanning_ && !clean(name).empty() && known(records_, address) == nullptr && known(found_, address) == nullptr) {
            add_found(address, name);
        }
    }

    void inquiry_stopped()
    {
        inquiring_ = false;
        cancelling_since_.reset();
    }

    void called(const platform::Address& address)
    {
        if (link_ != Link::Down || known(records_, address) == nullptr) {
            return;
        }
        if (held_until_called_ && held_ && held_->address == address) {
            held_.reset();
        }
        if (is_held_off(address)) {
            return;
        }
        const std::uint32_t now = clock_.now_ms();
        calling_ = Mark{address, now};
        if (!wanted_ && !retry_) {
            retry_ = Retry{address, now, now, 0, 0, true};
        }
    }

    void linked(const platform::Address& address)
    {
        const bool wanted = wanted_ && wanted_->device.address == address;
        const bool known_here = known(records_, address) != nullptr;
        const bool closing = link_ == Link::Closing && peer_ == address;
        const bool occupied = link_ == Link::Up && peer_ != address;
        if (closing || occupied || is_held_off(address) || (wanted_ && !wanted) || (!wanted && !known_here)) {
            radio_.disconnect(address);
            return;
        }
        if (link_ == Link::Connecting && peer_ != address) {
            radio_.disconnect(peer_);
        }
        link_ = Link::Up;
        peer_ = address;
        if (!known_here) {
            remember(address, wanted_->device.name);
        }
        last_ = address;
        wanted_.reset();
        retry_.reset();
        calling_.reset();
        held_.reset();
        std::erase_if(found_, [&](const Device& device) { return device.address == address; });
        save();
    }

    void unlinked(const platform::Address& address, bool lost)
    {
        if (link_ == Link::Down || peer_ != address) {
            return;
        }
        const Link was = link_;
        link_ = Link::Down;
        if (was == Link::Connecting) {
            attempt_failed(address);
        }
        else if (was == Link::Up) {
            retry_.reset();
            if (lost) {
                retry_ = Retry{address, clock_.now_ms(), clock_.now_ms(), reconnect_delays.front(), 1, false};
            }
        }
    }

    void confirm_requested(const platform::Address& address)
    {
        radio_.answer_confirm(address, trusted(address));
    }

    void pin_requested(const platform::Address& address)
    {
        radio_.answer_pin(address, trusted(address));
    }

    void shut_down()
    {
        wanted_.reset();
        retry_.reset();
        scanning_ = false;
        ready_ = false;
        calling_.reset();
        accepting_.reset();
        if (link_ == Link::Up || link_ == Link::Connecting) {
            close();
        }
    }

    void poll()
    {
        if (!ready_) {
            return;
        }
        expire();
        take_calls_when_idle();
        const std::uint32_t now = clock_.now_ms();
        if (wanted_ && (link_ == Link::Up || link_ == Link::Connecting) && peer_ != wanted_->device.address) {
            close();
        }
        std::optional<platform::Address> target;
        if (wanted_) {
            if (now - wanted_->from_ms >= wanted_->delay_ms) {
                target = wanted_->device.address;
            }
        }
        else if (retry_ && !scanning_ && now - retry_->from_ms >= retry_->delay_ms) {
            target = retry_->address;
        }
        if (calling_ && now - calling_->since_ms < follow_up_ms) {
            target.reset();
        }
        if (target && link_ == Link::Down) {
            if (inquiring_) {
                stop_inquiry();
                return;
            }
            link_ = Link::Connecting;
            take_calls_when_idle();
            peer_ = *target;
            link_since_ms_ = now;
            radio_.connect(peer_);
            return;
        }
        if (!scanning_) {
            if (inquiring_) {
                stop_inquiry();
            }
        }
        else if (!wanted_ && !inquiring_ && !asked_ && link_ != Link::Connecting) {
            look_around();
        }
    }

private:
    enum class Link : std::uint8_t {
        Down,
        Connecting,
        Up,
        Closing,
    };

    struct Device {
        platform::Address address;
        std::string name;
    };

    struct Wanted {
        Device device;
        std::uint32_t from_ms;
        std::uint32_t delay_ms;
    };

    struct Retry {
        platform::Address address;
        std::uint32_t started_ms;
        std::uint32_t from_ms;
        std::uint32_t delay_ms;
        std::size_t next;
        bool once;
    };

    struct Mark {
        platform::Address address;
        std::uint32_t since_ms;
    };

    static constexpr std::uint8_t format_version = 1;

    [[nodiscard]] static std::vector<std::string> names(const std::vector<Device>& devices)
    {
        std::vector<std::string> out;
        out.reserve(devices.size());
        for (const Device& device : devices) {
            out.push_back(device.name);
        }
        return out;
    }

    [[nodiscard]] static const Device* known(const std::vector<Device>& devices, const platform::Address& address)
    {
        const auto found = std::ranges::find(devices, address, &Device::address);
        return found == devices.end() ? nullptr : &*found;
    }

    [[nodiscard]] static const Device* named_in(const std::vector<Device>& devices, std::string_view name)
    {
        const auto found = std::ranges::find(devices, name, &Device::name);
        return found == devices.end() ? nullptr : &*found;
    }

    [[nodiscard]] static std::string clean(std::string_view name)
    {
        std::string out;
        for (const char c : name) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte >= 0x20 && byte != 0x7F && !(out.empty() && c == ' ')) {
                out.push_back(c);
            }
        }
        if (out.size() > longest_name) {
            std::size_t cut = longest_name;
            while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0U) == 0x80U) {
                --cut;
            }
            out.resize(cut);
        }
        while (!out.empty() && out.back() == ' ') {
            out.pop_back();
        }
        return out;
    }

    [[nodiscard]] std::string unique(const std::string& base) const
    {
        std::string candidate = base;
        for (int n = 2; named_in(records_, candidate) != nullptr || named_in(found_, candidate) != nullptr; ++n) {
            candidate = base + " " + std::to_string(n);
        }
        return candidate;
    }

    void add_found(const platform::Address& address, std::string_view name)
    {
        std::erase(nameless_, address);
        if (found_.size() < most_found) {
            found_.push_back({address, unique(clean(name))});
        }
    }

    void remember(const platform::Address& address, const std::string& name)
    {
        if (records_.size() == most_paired) {
            const platform::Address oldest = records_.front().address;
            records_.erase(records_.begin());
            radio_.forget(oldest);
        }
        records_.push_back({address, name});
    }

    void remove(const platform::Address& address)
    {
        std::erase_if(records_, [&](const Device& device) { return device.address == address; });
        radio_.forget(address);
    }

    [[nodiscard]] bool trusted(const platform::Address& address) const
    {
        if (known(records_, address) != nullptr || (wanted_ && wanted_->device.address == address)) {
            return true;
        }
        return link_ == Link::Connecting && peer_ == address;
    }

    void take_calls_when_idle()
    {
        const bool idle = link_ == Link::Down;
        if (accepting_ != idle) {
            accepting_ = idle;
            radio_.accept_calls(idle);
        }
    }

    void hold_off(const platform::Address& address, bool until_called)
    {
        held_until_called_ = until_called;
        held_ = Mark{address, clock_.now_ms()};
    }

    [[nodiscard]] bool is_held_off(const platform::Address& address) const
    {
        return held_ && held_->address == address && clock_.now_ms() - held_->since_ms < held_off_ms;
    }

    void close()
    {
        if (link_ == Link::Down || link_ == Link::Closing) {
            return;
        }
        link_ = Link::Closing;
        link_since_ms_ = clock_.now_ms();
        radio_.disconnect(peer_);
    }

    void attempt_failed(const platform::Address& address)
    {
        const std::uint32_t now = clock_.now_ms();
        if (wanted_ && wanted_->device.address == address) {
            wanted_->from_ms = now;
            wanted_->delay_ms = retry_ms;
        }
        else if (retry_ && retry_->address == address) {
            const std::uint32_t delay = reconnect_delays[std::min(retry_->next, reconnect_delays.size() - 1)];
            if (retry_->once || now - retry_->started_ms + delay >= give_up_ms) {
                retry_.reset();
                return;
            }
            retry_->from_ms = now;
            retry_->delay_ms = delay;
            ++retry_->next;
        }
    }

    void expire()
    {
        const std::uint32_t now = clock_.now_ms();
        const bool cancel_unanswered = cancelling_since_ && now - *cancelling_since_ >= cancelling_ms;
        if (cancel_unanswered || (inquiring_ && now - inquiry_since_ms_ >= inquiry_ms)) {
            inquiry_stopped();
        }
        if (retry_ && !retry_->once && link_ == Link::Down && now - retry_->started_ms >= give_up_ms) {
            retry_.reset();
        }
        if (asked_ && now - asked_->since_ms >= naming_ms) {
            asked_.reset();
        }
        if (link_ == Link::Connecting && now - link_since_ms_ >= attempt_ms) {
            const platform::Address address = peer_;
            close();
            attempt_failed(address);
        }
        else if (link_ == Link::Closing && now - link_since_ms_ >= closing_ms) {
            link_ = Link::Down;
        }
    }

    void stop_inquiry()
    {
        if (!cancelling_since_) {
            cancelling_since_ = clock_.now_ms();
            radio_.cancel_inquiry();
        }
    }

    void look_around()
    {
        if (!nameless_.empty()) {
            asked_ = Mark{nameless_.front(), clock_.now_ms()};
            nameless_.erase(nameless_.begin());
            radio_.request_name(asked_->address);
            return;
        }
        inquiring_ = true;
        inquiry_since_ms_ = clock_.now_ms();
        radio_.start_inquiry();
    }

    void load()
    {
        const std::optional<std::vector<std::uint8_t>> saved = storage_.read(file);
        if (!saved) {
            return;
        }
        Reader in{*saved};
        if (in.u8() != format_version) {
            return;
        }
        const bool has_last = in.u8() != 0;
        const platform::Address last = read_address(in);
        const std::size_t count = std::min<std::size_t>(in.u8(), most_paired);
        std::vector<Device> records;
        for (std::size_t i = 0; i < count; ++i) {
            const platform::Address address = read_address(in);
            records.push_back({address, in.text()});
        }
        if (!in.ok()) {
            return;
        }
        records_ = std::move(records);
        if (has_last) {
            last_ = last;
        }
    }

    [[nodiscard]] static platform::Address read_address(Reader& in)
    {
        platform::Address address{};
        for (std::uint8_t& byte : address) {
            byte = in.u8();
        }
        return address;
    }

    void save()
    {
        Bytes out;
        out.u8(format_version);
        out.u8(last_ ? 1 : 0);
        for (const std::uint8_t byte : last_.value_or(platform::Address{})) {
            out.u8(byte);
        }
        out.u8(static_cast<std::uint8_t>(records_.size()));
        for (const Device& device : records_) {
            for (const std::uint8_t byte : device.address) {
                out.u8(byte);
            }
            out.text(device.name);
        }
        storage_.write(file, out.data());
    }

    platform::Radio& radio_;
    const platform::Clock& clock_;
    platform::Storage& storage_;
    std::vector<Device> records_;
    std::optional<platform::Address> last_;
    std::vector<Device> found_;
    std::vector<platform::Address> nameless_;
    std::optional<Mark> asked_;
    std::optional<Mark> held_;
    std::optional<Mark> calling_;
    std::optional<Wanted> wanted_;
    std::optional<Retry> retry_;
    std::optional<std::uint32_t> cancelling_since_;
    std::optional<bool> accepting_;
    platform::Address peer_{};
    std::uint32_t link_since_ms_ = 0;
    std::uint32_t inquiry_since_ms_ = 0;
    Link link_ = Link::Down;
    bool scanning_ = false;
    bool inquiring_ = false;
    bool ready_ = false;
    bool held_until_called_ = false;
};

}
