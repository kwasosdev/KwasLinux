#include "kwasutil.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>
#include <sys/mount.h>

int cmd_mount(int argc, char** argv) {
    if (argc == 1) {
        std::ifstream f("/proc/mounts");
        if (!f) {
            std::perror("mount: /proc/mounts");
            return 1;
        }
        std::string dev, mnt, type, opts;
        int dump = 0, pass = 0;
        while (f >> dev >> mnt >> type >> opts >> dump >> pass) {
            std::cout << dev << " on " << mnt << " type " << type << " (" << opts << ")\n";
        }
        return 0;
    }

    std::string fstype;
    std::string data_opts;
    unsigned long flags = 0;
    std::vector<std::string> pos;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-t" && i + 1 < argc) {
            fstype = argv[++i];
        } else if (arg == "-o" && i + 1 < argc) {
            std::string_view o = argv[++i];
            if (o == "ro") flags |= MS_RDONLY;
            else if (o == "remount") flags |= MS_REMOUNT;
            else if (o == "bind") flags |= MS_BIND;
            else data_opts = std::string{o};
        } else {
            pos.emplace_back(arg);
        }
    }

    if (pos.size() != 2) {
        std::fputs("Usage: mount [-t fstype] [-o options] <source> <target>\n", stderr);
        return 1;
    }

    const char* fs_ptr = fstype.empty() ? nullptr : fstype.c_str();
    const void* opt_ptr = data_opts.empty() ? nullptr : data_opts.c_str();

    if (::mount(pos[0].c_str(), pos[1].c_str(), fs_ptr, flags, opt_ptr) < 0) {
        std::fprintf(stderr, "mount: %s -> %s: %s\n", pos[0].c_str(), pos[1].c_str(), std::strerror(errno));
        return 1;
    }
    return 0;
}
