#include "console.hpp"

#include <fcntl.h>
#include <string_view>

namespace kwas {

Fd open_console() noexcept {
    if (Fd f{::open("/sys/class/tty/console/active", O_RDONLY)}; f) {
        char buf[128]{};
        ssize_t n = ::read(f.get(), buf, sizeof(buf) - 1);
        if (n > 0) {
            std::string_view sv{buf, static_cast<size_t>(n)};
            if (sv.find("ttyS0") != std::string_view::npos) {
                if (Fd tty{::open("/dev/ttyS0", O_RDWR)}; tty) return tty;
            }
            if (sv.find("tty0") != std::string_view::npos ||
                sv.find("tty1") != std::string_view::npos) {
                if (Fd tty{::open("/dev/tty1", O_RDWR)}; tty) return tty;
            }
        }
    }

    if (Fd tty{::open("/dev/tty1", O_RDWR)}; tty) return tty;
    if (Fd tty{::open("/dev/ttyS0", O_RDWR)}; tty) return tty;
    return Fd{::open("/dev/console", O_RDWR)};
}

} // namespace kwas