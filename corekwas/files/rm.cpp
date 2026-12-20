#include "corekwas.hpp"

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

int cmd_rm(int argc, char** argv) {
    bool recursive = false;
    bool force = false;
    std::vector<fs::path> targets;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'r' || arg[j] == 'R') recursive = true;
                else if (arg[j] == 'f') force = true;
            }
        } else {
            targets.emplace_back(arg);
        }
    }

    if (targets.empty()) {
        if (!force) std::fputs("Usage: rm [-rf] <file>...\n", stderr);
        return force ? 0 : 1;
    }

    int ret = 0;
    for (const auto& p : targets) {
        std::error_code ec;
        if (!fs::exists(fs::symlink_status(p, ec))) {
            if (!force) {
                std::fprintf(stderr, "rm: cannot remove '%s': No such file or directory\n", p.c_str());
                ret = 1;
            }
            continue;
        }
        if (recursive) {
            fs::remove_all(p, ec);
        } else {
            fs::remove(p, ec);
        }
        if (ec && !force) {
            std::fprintf(stderr, "rm: cannot remove '%s': %s\n", p.c_str(), ec.message().c_str());
            ret = 1;
        }
    }
    return ret;
}
