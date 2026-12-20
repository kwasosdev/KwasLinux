#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

int cmd_touch(int argc, char** argv) {
    if (argc < 2) {
        std::fputs("Usage: touch <file>...\n", stderr);
        return 1;
    }

    int ret = 0;
    for (int i = 1; i < argc; ++i) {
        int fd = ::open(argv[i], O_WRONLY | O_CREAT, 0644);
        if (fd < 0) {
            std::fprintf(stderr, "touch: cannot touch '%s': %s\n", argv[i], std::strerror(errno));
            ret = 1;
            continue;
        }
        ::futimens(fd, nullptr);
        ::close(fd);
    }
    return ret;
}

