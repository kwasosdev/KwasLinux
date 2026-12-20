#include "corekwas.hpp"

#include <cstdio>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

int cmd_mv(int argc, char** argv) {
    std::vector<fs::path> paths;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] != '-') paths.emplace_back(argv[i]);
    }

    if (paths.size() < 2) {
        std::fputs("Usage: mv <source>... <dest>\n", stderr);
        return 1;
    }

    fs::path dest = paths.back();
    paths.pop_back();

    std::error_code ec;
    bool dest_is_dir = fs::is_directory(dest, ec);
    if (paths.size() > 1 && !dest_is_dir) {
        std::fprintf(stderr, "mv: target '%s' is not a directory\n", dest.c_str());
        return 1;
    }

    int ret = 0;
    for (const auto& src : paths) {
        fs::path target = dest_is_dir ? (dest / src.filename()) : dest;
        fs::rename(src, target, ec);
        if (ec) {
            fs::copy(src, target, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
            if (!ec) fs::remove_all(src, ec);
        }
        if (ec) {
            std::fprintf(stderr, "mv: '%s' -> '%s': %s\n", src.c_str(), target.c_str(), ec.message().c_str());
            ret = 1;
        }
    }
    return ret;
}
