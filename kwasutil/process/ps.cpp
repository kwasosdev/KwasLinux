#include "kwasutil.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct ProcInfo {
    int pid = 0;
    int ppid = 0;
    char state = '?';
    std::string cmd;
};

bool is_number(const std::string& s) noexcept {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
}

} // namespace

int cmd_ps(int argc, char** argv) {
    (void)argc;
    (void)argv;

    std::vector<ProcInfo> procs;
    std::error_code ec;

    for (const auto& entry : fs::directory_iterator("/proc", ec)) {
        std::string name = entry.path().filename().string();
        if (!is_number(name)) continue;

        std::ifstream stat_f(entry.path() / "stat");
        if (!stat_f) continue;

        std::string stat_line;
        std::getline(stat_f, stat_line);

        auto lparen = stat_line.find('(');
        auto rparen = stat_line.rfind(')');
        if (lparen == std::string::npos || rparen == std::string::npos || rparen <= lparen) continue;

        ProcInfo info;
        info.pid = std::stoi(name);
        std::string comm = stat_line.substr(lparen + 1, rparen - lparen - 1);

        std::string rest = stat_line.substr(rparen + 2);
        std::sscanf(rest.c_str(), "%c %d", &info.state, &info.ppid);

        std::ifstream cmd_f(entry.path() / "cmdline", std::ios::binary);
        std::string cmdline((std::istreambuf_iterator<char>(cmd_f)), std::istreambuf_iterator<char>());
        for (char& ch : cmdline) {
            if (ch == '\0') ch = ' ';
        }
        while (!cmdline.empty() && cmdline.back() == ' ') cmdline.pop_back();

        info.cmd = cmdline.empty() ? ("[" + comm + "]") : std::move(cmdline);
        procs.push_back(std::move(info));
    }

    std::sort(procs.begin(), procs.end(), [](const ProcInfo& a, const ProcInfo& b) {
        return a.pid < b.pid;
    });

    std::printf("%6s %6s %4s  %s\n", "PID", "PPID", "STAT", "COMMAND");
    for (const auto& p : procs) {
        std::printf("%6d %6d    %c  %s\n", p.pid, p.ppid, p.state, p.cmd.c_str());
    }
    return 0;
}
