#include "kwasutil.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_map>

namespace {

void print_val(unsigned long long kb, char unit) {
    if (unit == 'm') {
        std::printf("%10llu", kb / 1024);
    } else if (unit == 'h') {
        if (kb >= 1024ULL * 1024) {
            std::printf("%9.1fG", static_cast<double>(kb) / (1024.0 * 1024.0));
        } else if (kb >= 1024ULL) {
            std::printf("%9.1fM", static_cast<double>(kb) / 1024.0);
        } else {
            std::printf("%9lluK", kb);
        }
    } else {
        std::printf("%10llu", kb);
    }
}

} // namespace

int cmd_free(int argc, char** argv) {
    char unit = 'k';
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--human") unit = 'h';
        else if (arg == "-m") unit = 'm';
        else if (arg == "-k") unit = 'k';
    }

    std::ifstream f("/proc/meminfo");
    if (!f) {
        std::perror("free: /proc/meminfo");
        return 1;
    }

    std::unordered_map<std::string, unsigned long long> mem;
    std::string key, unit_str;
    unsigned long long val = 0;
    while (f >> key >> val) {
        if (!key.empty() && key.back() == ':') key.pop_back();
        mem[key] = val;
        std::getline(f, unit_str);
    }

    unsigned long long total = mem["MemTotal"];
    unsigned long long free_m = mem["MemFree"];
    unsigned long long buffers = mem["Buffers"];
    unsigned long long cached = mem["Cached"] + mem["SReclaimable"];
    unsigned long long avail = mem["MemAvailable"];
    unsigned long long used = (total > free_m + buffers + cached) ? (total - free_m - buffers - cached) : 0;

    unsigned long long swap_total = mem["SwapTotal"];
    unsigned long long swap_free = mem["SwapFree"];
    unsigned long long swap_used = (swap_total > swap_free) ? (swap_total - swap_free) : 0;

    std::printf("              %10s%10s%10s%10s%10s\n", "total", "used", "free", "buff/cache", "available");
    std::printf("Mem:          ");
    print_val(total, unit);
    print_val(used, unit);
    print_val(free_m, unit);
    print_val(buffers + cached, unit);
    print_val(avail, unit);
    std::putchar('\n');

    std::printf("Swap:         ");
    print_val(swap_total, unit);
    print_val(swap_used, unit);
    print_val(swap_free, unit);
    std::putchar('\n');
    return 0;
}
