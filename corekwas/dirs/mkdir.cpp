#include "corekwas.hpp"

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

int cmd_mkdir(int argc, char** argv) {
    bool parents = false;
    std::vector<fs::path> dirs;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-p" || arg == "--parents") {
            parents = true;
        } else {
            dirs.emplace_back(arg);
        }
    }

    if (dirs.empty()) {
        std::fputs("Usage: mkdir [-p] <dir>...\n", stderr);
        return 1;
    }

    int ret = 0;
    for (const auto& d : dirs) {
        std::error_code ec;
        bool ok = parents ? fs::create_directories(d, ec) : fs::create_directory(d, ec);
        if (!ok && ec) {
            std::fprintf(stderr, "mkdir: cannot create directory '%s': %s\n", d.c_str(), ec.message().c_str());
            ret = 1;
        }
    }
    return ret;
}
