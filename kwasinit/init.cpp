#include "console.hpp"
#include "fd.hpp"
#include "kmod.hpp"
#include "live.hpp"
#include "log.hpp"
#include "mount.hpp"
#include "process.hpp"
#include "shutdown.hpp"
#include "display.hpp"
#include "net.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>

#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <linux/reboot.h>

namespace fs = std::filesystem;

using namespace kwas;

int main() {
    if (::getpid() != 1) {
        std::fputs("init: must be run as PID 1\n", stderr);
        return 1;
    }

    ::reboot(LINUX_REBOOT_CMD_CAD_OFF);

    if (::mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr) == 0) {
        log_ok("Remounted root filesystem as private");
    }

    // Early initrd: сначала переключаем корень на SquashFS+OverlayFS.
    if (fs::exists("/.kwas_initrd")) {
        boot_live_overlay();
    }

    std::fputs("\nWelcome to \033[1;36mkwaslinux\033[0m!\n\n", stderr);

    mount_fs("proc",     "/proc", "proc");
    mount_fs("sysfs",    "/sys",  "sysfs");
    mount_fs("devtmpfs", "/dev",  "devtmpfs");
    mount_fs("tmpfs",    "/tmp",  "tmpfs");
    mount_fs("tmpfs",    "/run",  "tmpfs");

    if (Fd tty = open_console(); tty) {
        ::dup2(tty.get(), 0);
        ::dup2(tty.get(), 1);
        ::dup2(tty.get(), 2);
    }

    ::mkdir("/root", 0700);

    constexpr std::string_view hostname = "kwaslinux";
    if (::sethostname(hostname.data(), hostname.size()) == 0) {
        log_ok("Set hostname to kwaslinux");
    } else {
        log_fail("Failed to set hostname", errno);
    }

    ::setenv("PATH", "/bin:/sbin:/usr/bin:/usr/sbin", 1);
    ::setenv("HOME", "/root", 1);
    ::setenv("USER", "root", 1);
    ::setenv("TERM", "xterm-256color", 1);
    log_ok("Configured environment variables");

    load_hardware_modules();
    init_display();
    init_network();

    if (fs::exists("/usr/share/consolefonts/ter-u20n.psf")) {
        pid_t fpid = ::fork();
        if (fpid == 0) {
            ::execl("/usr/bin/setfont", "/usr/bin/setfont", "-q", "ter-u20n", nullptr);
            ::_exit(127);
        }
        if (fpid > 0) {
            int st = 0;
            ::waitpid(fpid, &st, 0);
            if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
                log_ok("Loaded console font (ter-u20n)");
            }
        }
    }

    sigset_t mask;
    ::sigemptyset(&mask);
    ::sigaddset(&mask, SIGCHLD);
    ::sigaddset(&mask, SIGTERM);
    ::sigaddset(&mask, SIGINT);
    ::sigaddset(&mask, SIGUSR1);
    ::sigaddset(&mask, SIGUSR2);
    ::sigprocmask(SIG_BLOCK, &mask, nullptr);

    Fd sfd{::signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK)};
    if (!sfd) {
        log_fail("Failed to create signalfd", errno);
        do_shutdown(ShutdownMode::PowerOff);
    }
    Fd uevent_fd{open_drm_uevent_socket()};
    log_ok("Initialized signal & hotplug dispatcher");

    log_ok("Reached target Basic System");
    log_info("Starting ksh on active console...");

    shell_pid = spawn({"/bin/ksh", "-l"});

    pollfd pfds[2] = {
        { sfd.get(),       POLLIN, 0 },
        { uevent_fd.get(), POLLIN, 0 }
    };
    nfds_t nfds = uevent_fd ? 2 : 1;

    for (;;) {
        if (::poll(pfds, nfds, -1) < 0) {
            if (errno == EINTR) continue;
            log_fail("poll failed", errno);
            break;
        }
        if (pfds[0].revents & POLLIN) {
            signalfd_siginfo si{};
            while (::read(sfd.get(), &si, sizeof si) == static_cast<ssize_t>(sizeof si)) {
                switch (si.ssi_signo) {
                    case SIGCHLD:
                        reap_zombies();
                        break;
                    case SIGTERM:
                        respawn_shell = false;
                        do_shutdown(ShutdownMode::Reboot);
                        break;
                    case SIGINT:
                        respawn_shell = false;
                        do_shutdown(ShutdownMode::PowerOff);
                        break;
                    case SIGUSR1:
                        respawn_shell = false;
                        do_shutdown(ShutdownMode::Halt);
                        break;
                    case SIGUSR2:
                        respawn_shell = false;
                        do_shutdown(ShutdownMode::PowerOff);
                        break;
                    default:
                        break;
                }
            }
        }
        if (uevent_fd && (pfds[1].revents & POLLIN)) {
            handle_drm_uevent(uevent_fd.get());
        }
    }

    do_shutdown(ShutdownMode::PowerOff);
}
