#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <unistd.h>

int cmd_rmdir(int argc, char** argv) {
    if (argc < 2) {
        std::fputs("Usage: rmdir <dir>...\n", stderr);
        return 1;
    }

    int ret = 0;
    for (int i = 1; i < argc; ++i) {
        if (::rmdir(argv[i]) < 0) {
            std::fprintf(stderr, "rmdir: failed to remove '%s': %s\n", argv[i], std::strerror(errno));
            ret = 1;
        }
    }
    return ret;
}

