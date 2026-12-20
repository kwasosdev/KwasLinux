#include "kwasutil.hpp"

#include <csignal>
#include <cstdio>
#include <string_view>
#include <unistd.h>
#include <sys/reboot.h>
#include <linux/reboot.h>

int cmd_halt(int argc, char** argv) {
    bool force = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-f" || arg == "--force") {
            force = true;
        } else {
            std::fprintf(stderr, "Usage: halt [-f]\n");
            return 1;
        }
    }

    if (force) {
        ::sync();
        if (::reboot(LINUX_REBOOT_CMD_HALT) < 0) {
            std::perror("halt");
            return 1;
        }
        return 0;
    }

    if (::kill(1, SIGUSR1) < 0) {
        std::perror("halt: kill(1)");
        return 1;
    }

    for (;;) ::pause();
}
