#include "kwasutil.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>
#include <sys/klog.h>

int cmd_dmesg(int argc, char** argv) {
    bool clear_buf = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-c" || arg == "--clear") clear_buf = true;
    }

    int sz = ::klogctl(10 /* SYSLOG_ACTION_SIZE_BUFFER */, nullptr, 0);
    if (sz <= 0) sz = 16384;

    std::vector<char> buf(static_cast<size_t>(sz) + 1, '\0');
    int action = clear_buf ? 4 /* READ_CLEAR */ : 3 /* READ_ALL */;
    int n = ::klogctl(action, buf.data(), sz);
    if (n < 0) {
        std::fprintf(stderr, "dmesg: klogctl: %s\n", std::strerror(errno));
        return 1;
    }

    bool at_line_start = true;
    for (int i = 0; i < n; ++i) {
        if (at_line_start && buf[i] == '<') {
            int j = i + 1;
            while (j < n && buf[j] != '>' && (j - i) < 6) ++j;
            if (j < n && buf[j] == '>') {
                i = j;
                at_line_start = false;
                continue;
            }
        }
        std::putchar(buf[i]);
        at_line_start = (buf[i] == '\n');
    }
    if (n > 0 && buf[n - 1] != '\n') std::putchar('\n');
    return 0;
}
