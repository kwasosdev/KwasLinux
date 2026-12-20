#include "shutdown.hpp"
#include "log.hpp"
#include "process.hpp"

#include <csignal>
#include <cstdio>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/wait.h>
#include <linux/reboot.h>

namespace kwas {

[[noreturn]] void do_shutdown(ShutdownMode mode) noexcept {
    respawn_shell = false;
    std::fputs("\n", stderr);

    switch (mode) {
        case ShutdownMode::Reboot:   log_info("Reached target Reboot.");   break;
        case ShutdownMode::PowerOff: log_info("Reached target Power-Off."); break;
        case ShutdownMode::Halt:     log_info("Reached target Halt.");     break;
    }

    if (shell_pid > 0) {
        ::kill(shell_pid, SIGKILL);
        ::waitpid(shell_pid, nullptr, 0);
        shell_pid = -1;
    }

    log_info("Sending SIGTERM to remaining processes...");
    ::kill(-1, SIGTERM);

    for (int i = 0; i < 3; ++i) {
        ::usleep(300'000);
        reap_zombies();
    }
    log_ok("Stopped all user processes");

    log_info("Sending SIGKILL to remaining processes...");
    ::kill(-1, SIGKILL);
    reap_zombies();
    log_ok("Killed remaining processes");

    ::sync();
    log_ok("Synced filesystems");

    if (::umount2("/run",  MNT_DETACH) == 0) log_ok("Unmounted /run");
    if (::umount2("/tmp",  MNT_DETACH) == 0) log_ok("Unmounted /tmp");
    if (::umount2("/sys",  MNT_DETACH) == 0) log_ok("Unmounted /sys");
    if (::umount2("/proc", MNT_DETACH) == 0) log_ok("Unmounted /proc");

    switch (mode) {
        case ShutdownMode::Reboot:
            log_info("Rebooting system...");
            ::reboot(LINUX_REBOOT_CMD_RESTART);
            break;
        case ShutdownMode::Halt:
            log_info("Halting system...");
            ::reboot(LINUX_REBOOT_CMD_HALT);
            break;
        case ShutdownMode::PowerOff:
        default:
            log_info("Powering off...");
            ::reboot(LINUX_REBOOT_CMD_POWER_OFF);
            break;
    }

    for (;;) ::pause();
}

} // namespace kwas