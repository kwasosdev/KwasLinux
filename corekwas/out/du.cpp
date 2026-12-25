#include "corekwas.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int cmd_du(int argc, char** argv) {
    bool human = false;
    std::vector<std::string> targets;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a[0] == '-' && a.size() > 1) {
            if (a.find('h') != std::string::npos) human = true;
        } else {
            targets.push_back(a);
        }
    }
    if (targets.empty()) targets.push_back(".");

    for (const auto& t : targets) {
        std::uintmax_t bytes = 0;
        std::error_code ec;
        if (fs::is_directory(t, ec)) {
            for (const auto& entry : fs::recursive_directory_iterator(t, fs::directory_options::skip_permission_denied, ec)) {
                if (entry.is_regular_file(ec)) bytes += entry.file_size(ec);
            }
        } else {
            bytes = fs::file_size(t, ec);
        }

        if (human) {
            const char* u[] = {"B", "K", "M", "G"};
            double sz = static_cast<double>(bytes);
            int idx = 0;
            while (sz >= 1024.0 && idx < 3) {
                sz /= 1024.0;
                ++idx;
            }
            std::printf("%.1f%s\t%s\n", sz, u[idx], t.c_str());
        } else {
            std::printf("%llu\t%s\n", static_cast<unsigned long long>((bytes + 1023) / 1024), t.c_str());
        }
    }
    return 0;
}
