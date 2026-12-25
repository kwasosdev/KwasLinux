#include "corekwas.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

int cmd_mktemp(int argc, char** argv) {
    bool is_dir = false;
    std::string tmpl = "/tmp/tmp.XXXXXX";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-d") {
            is_dir = true;
        } else if (arg == "-u" || arg == "-q") {
            continue;
        } else if (arg == "-p" && i + 1 < argc) {
            tmpl = std::string(argv[++i]) + "/tmp.XXXXXX";
        } else if (arg[0] != '-') {
            tmpl = arg;
        }
    }

    if (tmpl.find("XXXXXX") == std::string::npos) tmpl += ".XXXXXX";
    std::vector<char> buf(tmpl.begin(), tmpl.end());
    buf.push_back('\0');

    if (is_dir) {
        if (!::mkdtemp(buf.data())) return 1;
    } else {
        int fd = ::mkstemp(buf.data());
        if (fd < 0) return 1;
        ::close(fd);
    }

    std::printf("%s\n", buf.data());
    return 0;
}
