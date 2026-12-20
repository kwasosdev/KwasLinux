#include "kwasutil.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>
#include <sys/mount.h>

int cmd_umount(int argc, char** argv) {
    int flags = 0;
    std::vector<const char*> targets;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-l" || arg == "--lazy") flags |= MNT_DETACH;
        else if (arg == "-f" || arg == "--force") flags |= MNT_FORCE;
        else targets.push_back(argv[i]);
    }

    if (targets.empty()) {
        std::fputs("Usage: umount [-lf] <target>...\n", stderr);
        return 1;
    }

    int ret = 0;
    for (const char* t : targets) {
        if (::umount2(t, flags) < 0) {
            std::fprintf(stderr, "umount: %s: %s\n", t, std::strerror(errno));
            ret = 1;
        }
    }
    return ret;
}
