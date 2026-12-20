#include "kwasutil.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <sys/utsname.h>

int cmd_uname(int argc, char** argv) {
    bool s = false, n = false, r = false, v = false, m = false;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                switch (arg[j]) {
                    case 'a': s = n = r = v = m = true; break;
                    case 's': s = true; break;
                    case 'n': n = true; break;
                    case 'r': r = true; break;
                    case 'v': v = true; break;
                    case 'm': m = true; break;
                    default:
                        std::fprintf(stderr, "uname: invalid option -- '%c'\n", arg[j]);
                        return 1;
                }
            }
        }
    }

    if (!s && !n && !r && !v && !m) s = true;

    utsname u{};
    if (::uname(&u) < 0) {
        std::fprintf(stderr, "uname: %s\n", std::strerror(errno));
        return 1;
    }

    bool first = true;
    auto emit = [&](const char* val) {
        if (!first) std::putchar(' ');
        std::fputs(val, stdout);
        first = false;
    };

    if (s) emit(u.sysname);
    if (n) emit(u.nodename);
    if (r) emit(u.release);
    if (v) emit(u.version);
    if (m) emit(u.machine);
    std::putchar('\n');
    return 0;
}
