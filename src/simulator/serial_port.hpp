#pragma once

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "platform/file_descriptor.hpp"

namespace simulator {

class SerialPort {
public:
    [[nodiscard]] static std::expected<SerialPort, std::error_code> open(const char* path);

    [[nodiscard]] std::optional<std::vector<std::string>> read_lines();
    [[nodiscard]] bool write(std::string_view bytes);
    void discard_input();

private:
    explicit SerialPort(platform::FileDescriptor file);

    platform::FileDescriptor file_;
    std::string pending_;
};

}