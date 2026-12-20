#include "kwasutil.hpp"

#include <cstdio>
#include <ctime>
#include <fstream>
#include <sys/sysinfo.h>

int cmd_uptime(int argc, char** argv) {
    (void)argc;
    (void)argv;

    struct sysinfo info{};
    if (::sysinfo(&info) < 0) {
        std::perror("uptime");
        return 1;
    }

    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
    ::localtime_r(&now, &tm_now);

    long up = info.uptime;
    long days = up / 86400;
    long hours = (up % 86400) / 3600;
    long mins = (up % 3600) / 60;

    std::printf(" %02d:%02d:%02d up ", tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);
    if (days > 0) {
        std::printf("%ld day%s, ", days, days == 1 ? "" : "s");
    }
    if (hours > 0) {
        std::printf("%ld:%02ld, ", hours, mins);
    } else {
        std::printf("%ld min, ", mins);
    }

    double l1 = 0.0, l5 = 0.0, l15 = 0.0;
    if (std::ifstream f("/proc/loadavg"); f) {
        f >> l1 >> l5 >> l15;
    }
    std::printf("load average: %.2f, %.2f, %.2f\n", l1, l5, l15);
    return 0;
}
