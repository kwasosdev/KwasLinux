#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

extern char** environ;

int cmd_env(int argc, char** argv) {
    bool ignore_env = false;
    std::vector<std::string> unset_vars;
    std::vector<std::string> set_vars;
    int cmd_idx = argc;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-i" || arg == "--ignore-environment" || arg == "-") {
            ignore_env = true;
        } else if (arg == "-u" && i + 1 < argc) {
            unset_vars.emplace_back(argv[++i]);
        } else if (arg == "--") {
            cmd_idx = i + 1;
            break;
        } else if (arg.starts_with("-") && arg.size() > 1) {
            std::fprintf(stderr, "env: invalid option -- '%.*s'\n",
                         static_cast<int>(arg.size()), arg.data());
            return 125;
        } else if (arg.find('=') != std::string_view::npos) {
            set_vars.emplace_back(arg);
        } else {
            cmd_idx = i;
            break;
        }
    }

    if (ignore_env) {
        ::clearenv();
    }
    for (const auto& u : unset_vars) {
        ::unsetenv(u.c_str());
    }
    for (const auto& kv : set_vars) {
        auto eq = kv.find('=');
        std::string k = kv.substr(0, eq);
        std::string v = kv.substr(eq + 1);
        ::setenv(k.c_str(), v.c_str(), 1);
    }

    if (cmd_idx >= argc) {
        if (environ) {
            for (char** ep = environ; *ep; ++ep) {
                std::printf("%s\n", *ep);
            }
        }
        return 0;
    }

    std::vector<char*> child_argv;
    for (int i = cmd_idx; i < argc; ++i) {
        child_argv.push_back(argv[i]);
    }
    child_argv.push_back(nullptr);

    ::execvp(child_argv[0], child_argv.data());
    std::fprintf(stderr, "env: '%s': %s\n", child_argv[0], std::strerror(errno));
    return (errno == ENOENT) ? 127 : 126;
}
