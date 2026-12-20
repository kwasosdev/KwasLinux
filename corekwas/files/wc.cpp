#include "corekwas.hpp"

#include <cctype>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Counts {
    unsigned long long lines = 0;
    unsigned long long words = 0;
    unsigned long long bytes = 0;
};

Counts count_stream(std::istream& in) {
    Counts c{};
    bool in_word = false;
    char ch;
    while (in.get(ch)) {
        ++c.bytes;
        if (ch == '\n') ++c.lines;
        if (std::isspace(static_cast<unsigned char>(ch))) {
            in_word = false;
        } else if (!in_word) {
            in_word = true;
            ++c.words;
        }
    }
    return c;
}

void print_counts(const Counts& c, bool show_l, bool show_w, bool show_c, const std::string& name) {
    if (show_l) std::printf("%8llu", c.lines);
    if (show_w) std::printf("%8llu", c.words);
    if (show_c) std::printf("%8llu", c.bytes);
    if (!name.empty()) std::printf(" %s", name.c_str());
    std::printf("\n");
}

} // namespace

int cmd_wc(int argc, char** argv) {
    bool show_l = false, show_w = false, show_c = false;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'l') show_l = true;
                else if (arg[j] == 'w') show_w = true;
                else if (arg[j] == 'c') show_c = true;
            }
        } else {
            files.emplace_back(arg);
        }
    }

    if (!show_l && !show_w && !show_c) {
        show_l = show_w = show_c = true;
    }

    if (files.empty()) {
        print_counts(count_stream(std::cin), show_l, show_w, show_c, "");
        return 0;
    }

    Counts total{};
    int ret = 0;
    for (const auto& file : files) {
        std::ifstream f(file, std::ios::binary);
        if (!f) {
            std::fprintf(stderr, "wc: %s: No such file or directory\n", file.c_str());
            ret = 1;
            continue;
        }
        Counts c = count_stream(f);
        total.lines += c.lines;
        total.words += c.words;
        total.bytes += c.bytes;
        print_counts(c, show_l, show_w, show_c, file);
    }

    if (files.size() > 1) {
        print_counts(total, show_l, show_w, show_c, "total");
    }
    return ret;
}

