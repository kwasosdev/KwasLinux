#include "kwasutil.hpp"

#include <cstdio>
#include <string_view>

int cmd_shutdown(int argc, char** argv) {
    enum class Action { PowerOff, Reboot, Halt };
    Action act = Action::PowerOff;
    bool force = false;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-r" || arg == "--reboot") {
            act = Action::Reboot;
        } else if (arg == "-H" || arg == "--halt") {
            act = Action::Halt;
        } else if (arg == "-h" || arg == "-P" || arg == "--poweroff" || arg == "now") {
            act = Action::PowerOff;
        } else if (arg == "-f" || arg == "--force") {
            force = true;
        } else {
            std::fprintf(stderr, "Usage: shutdown [-h|-P|-r|-H] [-f] [now]\n");
            return 1;
        }
    }

    char arg_f[] = "-f";
    char* fwd_force[3]  = { argv[0], arg_f, nullptr };
    char* fwd_normal[2] = { argv[0], nullptr };
    char** fwd   = force ? fwd_force : fwd_normal;
    int fwd_argc = force ? 2 : 1;

    switch (act) {
        case Action::Reboot:   return cmd_reboot(fwd_argc, fwd);
        case Action::Halt:     return cmd_halt(fwd_argc, fwd);
        case Action::PowerOff: return cmd_poweroff(fwd_argc, fwd);
    }
    return 0;
}