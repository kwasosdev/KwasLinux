#include "kwasutil.hpp"

#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

int parse_signal(std::string_view s) noexcept {
    if (s.starts_with("SIG")) s.remove_prefix(3);
    if (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0]))) {
        return std::atoi(std::string{s}.c_str());
    }
    if (s == "HUP")  return SIGHUP;
    if (s == "INT")  return SIGINT;
    if (s == "QUIT") return SIGQUIT;
    if (s == "KILL") return SIGKILL;
    if (s == "USR1") return SIGUSR1;
    if (s == "USR2") return SIGUSR2;
    if (s == "TERM") return SIGTERM;
    if (s == "CONT") return SIGCONT;
    if (s == "STOP") return SIGSTOP;
    return -1;
}

} // namespace

int cmd_kill(int argc, char** argv) {
    int sig = SIGTERM;
    std::vector<pid_t> pids;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-l") {
            std::puts("1) HUP  2) INT  3) QUIT  9) KILL  10) USR1  12) USR2  15) TERM  18) CONT  19) STOP");
            return 0;
        }
        if (arg == "-s" && i + 1 < argc) {
            sig = parse_signal(argv[++i]);
            if (sig < 0) {
                std::fprintf(stderr, "kill: invalid signal '%s'\n", argv[i]);
                return 1;
            }
        } else if (arg.starts_with('-') && arg.size() > 1 && pids.empty()) {
            sig = parse_signal(arg.substr(1));
            if (sig < 0) {
                std::fprintf(stderr, "kill: invalid signal '%s'\n", argv[i]);
                return 1;
            }
        } else {
            pids.push_back(static_cast<pid_t>(std::strtol(argv[i], nullptr, 10)));
        }
    }

    if (pids.empty()) {
        std::fputs("Usage: kill [-s sig | -sig] <pid>...\n", stderr);
        return 1;
    }

    int ret = 0;
    for (pid_t p : pids) {
        if (::kill(p, sig) < 0) {
            std::fprintf(stderr, "kill: (%d): %s\n", p, std::strerror(errno));
            ret = 1;
        }
    }
    return ret;
}
