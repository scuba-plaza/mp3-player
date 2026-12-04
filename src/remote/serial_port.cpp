#include "remote/serial_port.hpp"

#include <array>
#include <cerrno>
#include <cstddef>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace remote {
namespace {

constexpr int write_timeout_ms = 1000;
constexpr std::size_t longest_pending = 65536;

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
    options.c_cflag &= ~static_cast<tcflag_t>(HUPCL);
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
        else if (errno == EAGAIN) {
            pollfd waiting{file_.get(), POLLOUT, 0};
            if (::poll(&waiting, 1, write_timeout_ms) <= 0) {
                return false;
            }
        }
        else if (errno != EINTR) {
            return false;
        }
    }
    return true;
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

    if (pending_.size() > longest_pending && pending_.find('\n') == std::string::npos) {
        pending_.clear();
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