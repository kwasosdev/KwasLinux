#include "corekwas.hpp"

#include <cstdio>
#include <string_view>

int cmd_echo(int argc, char** argv) {
    bool newline = true;
    bool escape = false;
    int idx = 1;

    while (idx < argc) {
        std::string_view arg = argv[idx];
        if (arg == "-n") { newline = false; ++idx; }
        else if (arg == "-e") { escape = true; ++idx; }
        else if (arg == "-ne" || arg == "-en") { newline = false; escape = true; ++idx; }
        else break;
    }

    for (int i = idx; i < argc; ++i) {
        if (i > idx) std::putchar(' ');
        std::string_view s = argv[i];
        if (!escape) {
            std::fwrite(s.data(), 1, s.size(), stdout);
            continue;
        }
        for (size_t j = 0; j < s.size(); ++j) {
            if (s[j] == '\\' && j + 1 < s.size()) {
                switch (s[++j]) {
                    case 'n': std::putchar('\n'); break;
                    case 't': std::putchar('\t'); break;
                    case 'r': std::putchar('\r'); break;
                    case 'e': std::putchar('\033'); break;
                    case '\\': std::putchar('\\'); break;
                    default: std::putchar('\\'); std::putchar(s[j]); break;
                }
            } else {
                std::putchar(s[j]);
            }
        }
    }
    if (newline) std::putchar('\n');
    std::fflush(stdout);
    return 0;
}
