#include "simulator/serial_port.hpp"

#include <array>
#include <cerrno>
#include <cstddef>
#include <utility>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

namespace simulator {
namespace {

std::error_code last_error()
{
    return {errno, std::system_category()};
}

}

SerialPort::SerialPort(platform::FileDescriptor file)
    : file_{std::move(file)}
{
}

std::expected<SerialPort, std::error_code> SerialPort::open(const char* path)
{
    const int fd = ::open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        return std::unexpected{last_error()};
    }
    platform::FileDescriptor file{fd};

    termios options{};
    if (::tcgetattr(file.get(), &options) != 0) {
        return std::unexpected{last_error()};
    }
    ::cfmakeraw(&options);
    ::cfsetspeed(&options, B115200);
    options.c_cflag |= CLOCAL | CREAD;
    if (::tcsetattr(file.get(), TCSANOW, &options) != 0) {
        return std::unexpected{last_error()};
    }
    return SerialPort{std::move(file)};
}

bool SerialPort::write(std::string_view bytes)
{
    while (!bytes.empty()) {
        const ssize_t count = ::write(file_.get(), bytes.data(), bytes.size());
        if (count > 0) {
            bytes.remove_prefix(static_cast<std::size_t>(count));
        }
        else if (errno != EAGAIN && errno != EINTR) {
            return false;
        }
    }
    return true;
}

void SerialPort::discard_input()
{
    ::tcflush(file_.get(), TCIFLUSH);
}

std::optional<std::vector<std::string>> SerialPort::read_lines()
{
    std::array<char, 256> buffer{};
    while (true) {
        const ssize_t count = ::read(file_.get(), buffer.data(), buffer.size());
        if (count > 0) {
            pending_.append(buffer.data(), static_cast<std::size_t>(count));
            continue;
        }
        if (count < 0 && (errno == EAGAIN || errno == EINTR)) {
            break;
        }
        return std::nullopt;
    }

    std::vector<std::string> lines;
    std::size_t start = 0;
    for (std::size_t end = pending_.find('\n'); end != std::string::npos; end = pending_.find('\n', start)) {
        lines.push_back(pending_.substr(start, end + 1 - start));
        start = end + 1;
    }
    pending_.erase(0, start);
    return lines;
}

}