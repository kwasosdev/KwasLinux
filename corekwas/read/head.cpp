#include "corekwas.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void head_stream(std::istream& in, size_t max_lines) {
    std::string line;
    size_t count = 0;
    while (count < max_lines && std::getline(in, line)) {
        std::cout << line << '\n';
        ++count;
    }
}

} // namespace

int cmd_head(int argc, char** argv) {
    size_t lines = 10;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-n" && i + 1 < argc) {
            lines = static_cast<size_t>(std::strtoull(argv[++i], nullptr, 10));
        } else if (arg.starts_with('-') && arg.size() > 1 && std::isdigit(static_cast<unsigned char>(arg[1]))) {
            lines = static_cast<size_t>(std::strtoull(arg.substr(1).data(), nullptr, 10));
        } else {
            files.emplace_back(arg);
        }
    }

    if (files.empty()) {
        head_stream(std::cin, lines);
        return 0;
    }

    int ret = 0;
    for (size_t i = 0; i < files.size(); ++i) {
        std::ifstream f(files[i]);
        if (!f) {
            std::fprintf(stderr, "head: cannot open '%s'\n", files[i].c_str());
            ret = 1;
            continue;
        }
        if (files.size() > 1) {
            if (i > 0) std::cout << '\n';
            std::cout << "==> " << files[i] << " <==\n";
        }
        head_stream(f, lines);
    }
    return ret;
}

