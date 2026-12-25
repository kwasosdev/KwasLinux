#include "corekwas.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

int cmd_which(int argc, char** argv) {
    if (argc < 2) return 1;
    const char* path_env = std::getenv("PATH");
    std::string path = path_env ? path_env : "/usr/bin:/bin:/usr/sbin:/sbin";
    int status = 0;

    for (int i = 1; i < argc; ++i) {
        std::string prog = argv[i];
        if (prog.find('/') != std::string::npos) {
            if (::access(prog.c_str(), X_OK) == 0) {
                std::printf("%s\n", prog.c_str());
            } else {
                status = 1;
            }
            continue;
        }
        bool found = false;
        size_t start = 0;
        while (true) {
            size_t end = path.find(':', start);
            std::string dir = (end == std::string::npos) ? path.substr(start) : path.substr(start, end - start);
            if (dir.empty()) dir = ".";
            std::string candidate = dir + "/" + prog;
            struct stat st{};
            if (::stat(candidate.c_str(), &st) == 0 && !S_ISDIR(st.st_mode) && ::access(candidate.c_str(), X_OK) == 0) {
                std::printf("%s\n", candidate.c_str());
                found = true;
                break;
            }
            if (end == std::string::npos) break;
            start = end + 1;
        }
        if (!found) status = 1;
    }
    return status;
}
