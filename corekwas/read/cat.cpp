#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace {

bool dump_fd(int fd) noexcept {
    char buf[8192];
    for (;;) {
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return true;
        ssize_t written = 0;
        while (written < n) {
            ssize_t w = ::write(STDOUT_FILENO, buf + written, static_cast<size_t>(n - written));
            if (w < 0) {
                if (errno == EINTR) continue;
                return false;
            }
            written += w;
        }
    }
}

} // namespace

int cmd_cat(int argc, char** argv) {
    if (argc < 2) {
        return dump_fd(STDIN_FILENO) ? 0 : 1;
    }

    int ret = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-") == 0) {
            if (!dump_fd(STDIN_FILENO)) ret = 1;
            continue;
        }
        int fd = ::open(argv[i], O_RDONLY);
        if (fd < 0) {
            std::fprintf(stderr, "cat: %s: %s\n", argv[i], std::strerror(errno));
            ret = 1;
            continue;
        }
        if (!dump_fd(fd)) {
            std::fprintf(stderr, "cat: %s: %s\n", argv[i], std::strerror(errno));
            ret = 1;
        }
        ::close(fd);
    }
    return ret;
}
