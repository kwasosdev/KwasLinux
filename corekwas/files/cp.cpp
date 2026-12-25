#include "corekwas.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

int cmd_cp(int argc, char** argv) {
    bool recursive = false;
    bool archive = false;
    std::vector<fs::path> paths;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-r" || arg == "-R" || arg == "--recursive") {
            recursive = true;
        } else if (arg == "-a" || arg == "--archive") {
            recursive = true;
            archive = true;
        } else {
            paths.emplace_back(arg);
        }
    }

    if (paths.size() < 2) {
        std::fputs("Usage: cp [-a|-r] <source>... <dest>\n", stderr);
        return 1;
    }

    fs::path dest = paths.back();
    paths.pop_back();

    std::error_code ec;
    bool dest_is_dir = fs::is_directory(dest, ec);
    if (paths.size() > 1 && !dest_is_dir) {
        std::fprintf(stderr, "cp: target '%s' is not a directory\n", dest.c_str());
        return 1;
    }

    auto opts = fs::copy_options::overwrite_existing;
    if (recursive) opts |= fs::copy_options::recursive;
    if (archive) opts |= fs::copy_options::copy_symlinks;

    int ret = 0;
    for (const auto& src : paths) {
        if (!recursive && fs::is_directory(src, ec)) {
            std::fprintf(stderr, "cp: -r not specified; omitting directory '%s'\n", src.c_str());
            ret = 1;
            continue;
        }
        fs::path target = dest_is_dir ? (dest / src.filename()) : dest;
        fs::copy(src, target, opts, ec);
        if (ec) {
            std::fprintf(stderr, "cp: '%s' -> '%s': %s\n", src.c_str(), target.c_str(), ec.message().c_str());
            ret = 1;
        }
    }
    return ret;
}