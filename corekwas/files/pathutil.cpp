#include "corekwas.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace {

std::string compute_basename(std::string_view p) {
    if (p.empty()) return ".";
    while (p.size() > 1 && p.back() == '/') {
        p.remove_suffix(1);
    }
    if (p == "/") return "/";
    auto slash = p.find_last_of('/');
    if (slash == std::string_view::npos) return std::string(p);
    return std::string(p.substr(slash + 1));
}

std::string compute_dirname(std::string_view p) {
    if (p.empty()) return ".";
    while (p.size() > 1 && p.back() == '/') {
        p.remove_suffix(1);
    }
    if (p == "/") return "/";
    auto slash = p.find_last_of('/');
    if (slash == std::string_view::npos) return ".";
    while (slash > 0 && p[slash - 1] == '/') {
        --slash;
    }
    if (slash == 0) return "/";
    return std::string(p.substr(0, slash));
}

} // namespace

int cmd_basename(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: basename NAME [SUFFIX]\n");
        return 1;
    }
    std::string res = compute_basename(argv[1]);
    if (argc >= 3) {
        std::string_view suffix = argv[2];
        if (!suffix.empty() && res.size() > suffix.size() && res.ends_with(suffix)) {
            res.resize(res.size() - suffix.size());
        }
    }
    std::printf("%s\n", res.c_str());
    return 0;
}

int cmd_dirname(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: dirname NAME...\n");
        return 1;
    }
    for (int i = 1; i < argc; ++i) {
        std::printf("%s\n", compute_dirname(argv[i]).c_str());
    }
    return 0;
}
