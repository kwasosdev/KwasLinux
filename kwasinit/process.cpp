#include "process.hpp"
#include "console.hpp"
#include "fd.hpp"
#include "log.hpp"

#include <cerrno>
#include <cstring>
#include <signal.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>

namespace kwas {

pid_t shell_pid     = -1;
bool  respawn_shell = true;

pid_t spawn(std::vector<std::string> args) noexcept {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (auto& s : args) argv.push_back(s.data());
    argv.push_back(nullptr);

    pid_t p = ::fork();
    if (p < 0) {
        log_fail("Failed to fork process", errno);
        return -1;
    }
    if (p == 0) {
        ::setsid();
        sigset_t empty;
        ::sigemptyset(&empty);
        ::sigprocmask(SIG_SETMASK, &empty, nullptr);

        if (Fd tty = open_console(); tty) {
            ::ioctl(tty.get(), TIOCSCTTY, 0);
            ::dup2(tty.get(), 0);
            ::dup2(tty.get(), 1);
            ::dup2(tty.get(), 2);
        }
        ::execvp(argv[0], argv.data());
        log_fail("Failed to execute " + args[0], errno);
        ::_exit(127);
    }
    return p;
}

void reap_zombies() noexcept {
    int st;
    pid_t p;
    while ((p = ::waitpid(-1, &st, WNOHANG)) > 0) {
        if (p == shell_pid) {
            shell_pid = -1;
            if (respawn_shell) {
                log_info("Shell exited, respawning...");
                shell_pid = spawn({"/bin/ksh", "-l"});
            }
        }
    }
}

} // namespace kwas