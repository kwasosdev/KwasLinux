#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>
#include <unistd.h>

int cmd_ln(int argc, char** argv) {
    bool symbolic = false;
    bool force = false;
    std::vector<const char*> paths;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 's') symbolic = true;
                else if (arg[j] == 'f') force = true;
            }
        } else {
            paths.push_back(argv[i]);
        }
    }

    if (paths.size() != 2) {
        std::fputs("Usage: ln [-sf] <target> <link_name>\n", stderr);
        return 1;
    }

    if (force) {
        ::unlink(paths[1]);
    }

    int res = symbolic ? ::symlink(paths[0], paths[1]) : ::link(paths[0], paths[1]);
    if (res < 0) {
        std::fprintf(stderr, "ln: failed to create link '%s': %s\n", paths[1], std::strerror(errno));
        return 1;
    }
    return 0;
}
