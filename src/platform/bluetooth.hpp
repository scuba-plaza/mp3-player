#pragma once

#include <optional>
#include <string>
#include <vector>

namespace platform {

class Bluetooth {
public:
    virtual ~Bluetooth() = default;
    [[nodiscard]] virtual std::vector<std::string> paired() const = 0;
    [[nodiscard]] virtual std::vector<std::string> found() const = 0;
    [[nodiscard]] virtual std::optional<std::string> connected() const = 0;
    virtual void connect(const std::string& name) = 0;
    virtual void cancel() = 0;
    virtual void disconnect() = 0;
    virtual void forget(const std::string& name) = 0;
    virtual void scan(bool on) = 0;
};

}
