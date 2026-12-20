#include "kwasutil.hpp"

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

namespace {

bool wildcard_match(std::string_view pat, std::string_view str) noexcept {
    size_t p = 0, s = 0, star = std::string_view::npos, match = 0;
    while (s < str.size()) {
        if (p < pat.size() && (pat[p] == '?' || pat[p] == str[s])) {
            ++p; ++s;
        } else if (p < pat.size() && pat[p] == '*') {
            star = p++;
            match = s;
        } else if (star != std::string_view::npos) {
            p = star + 1;
            s = ++match;
        } else {
            return false;
        }
    }
    while (p < pat.size() && pat[p] == '*') ++p;
    return p == pat.size();
}

} // namespace

int cmd_find(int argc, char** argv) {
    fs::path root = ".";
    std::string name_pat;
    char type_filter = '\0';
    int idx = 1;

    if (idx < argc && argv[idx][0] != '-') {
        root = argv[idx++];
    }

    while (idx < argc) {
        std::string_view arg = argv[idx];
        if (arg == "-name" && idx + 1 < argc) {
            name_pat = argv[++idx];
        } else if (arg == "-type" && idx + 1 < argc) {
            type_filter = argv[++idx][0];
        } else {
            std::fprintf(stderr, "Usage: find [path] [-name pattern] [-type f|d|l]\n");
            return 1;
        }
        ++idx;
    }

    auto check_and_print = [&](const fs::path& p) {
        std::error_code ec;
        auto st = fs::symlink_status(p, ec);
        if (ec) return;

        if (type_filter == 'f' && !fs::is_regular_file(st)) return;
        if (type_filter == 'd' && !fs::is_directory(st)) return;
        if (type_filter == 'l' && !fs::is_symlink(st)) return;

        if (!name_pat.empty()) {
            std::string fname = p.filename().string();
            if (fname.empty()) fname = p.string();
            if (!wildcard_match(name_pat, fname)) return;
        }
        std::cout << p.string() << '\n';
    };

    std::error_code ec;
    if (!fs::exists(fs::symlink_status(root, ec))) {
        std::fprintf(stderr, "find: '%s': No such file or directory\n", root.c_str());
        return 1;
    }

    check_and_print(root);
    if (fs::is_directory(root, ec)) {
        for (const auto& entry : fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec)) {
            check_and_print(entry.path());
        }
    }
    return 0;
}
