#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

int cmd_chmod(int argc, char** argv) {
    if (argc < 3) {
        std::fputs("Usage: chmod <octal_mode> <file>...\n", stderr);
        return 1;
    }

    char* end = nullptr;
    unsigned long mode = std::strtoul(argv[1], &end, 8);
    if (*argv[1] == '\0' || *end != '\0' || mode > 07777) {
        std::fprintf(stderr, "chmod: invalid mode: '%s'\n", argv[1]);
        return 1;
    }

    int ret = 0;
    for (int i = 2; i < argc; ++i) {
        if (::chmod(argv[i], static_cast<mode_t>(mode)) < 0) {
            std::fprintf(stderr, "chmod: cannot access '%s': %s\n", argv[i], std::strerror(errno));
            ret = 1;
        }
    }
    return ret;
}

