#include "kwasutil.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

namespace {

struct Applet {
    std::string_view name;
    int (*fn)(int, char**);
};

constexpr Applet APPLETS[] = {
    {"dmesg",    cmd_dmesg},
    {"find",     cmd_find},
    {"free",     cmd_free},
    {"grep",     cmd_grep},
    {"halt",     cmd_halt},
    {"insmod",   cmd_insmod},
    {"kill",     cmd_kill},
    {"lsmod",    cmd_lsmod},
    {"modprobe", cmd_modprobe},
    {"mount",    cmd_mount},
    {"poweroff", cmd_poweroff},
    {"ps",       cmd_ps},
    {"reboot",   cmd_reboot},
    {"rmmod",    cmd_rmmod},
    {"shutdown", cmd_shutdown},
    {"umount",   cmd_umount},
    {"uname",    cmd_uname},
    {"uptime",   cmd_uptime},
    {"setfont",  cmd_setfont},
    {"dhcp",     cmd_dhcp},
    {"ip",       cmd_ip},
    {"ping",     cmd_ping},
    {"cpio",     cmd_cpio},
    {"depmod",   cmd_depmod},
    {"curl",     cmd_curl},
    {"fetch",    cmd_fetch},
    {"wget",     cmd_wget},
};

std::string_view base_name(std::string_view path) noexcept {
    auto pos = path.find_last_of('/');
    return (pos == std::string_view::npos) ? path : path.substr(pos + 1);
}

} // namespace

int main(int argc, char** argv) {
    std::string_view prog = base_name(argv[0]);

    if (prog == "kwasutil") {
        if (argc < 2) {
            std::fprintf(stderr, "kwasutil multi-call binary. Applets:\n ");
            for (const auto& a : APPLETS) {
                std::fprintf(stderr, " %.*s", static_cast<int>(a.name.size()), a.name.data());
            }
            std::fprintf(stderr, "\n");
            return 1;
        }
        prog = argv[1];
        --argc;
        ++argv;
    }

    for (const auto& a : APPLETS) {
        if (prog == a.name) {
            return a.fn(argc, argv);
        }
    }

    std::fprintf(stderr, "kwasutil: unknown applet '%.*s'\n",
                 static_cast<int>(prog.size()), prog.data());
    return 127;
}
