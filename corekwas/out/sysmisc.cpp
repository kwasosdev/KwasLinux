#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace fs = std::filesystem;

int cmd_pwd(int, char**) {
    std::error_code ec;
    auto p = fs::current_path(ec);
    if (ec) {
        std::fprintf(stderr, "pwd: %s\n", ec.message().c_str());
        return 1;
    }
    std::printf("%s\n", p.c_str());
    return 0;
}

int cmd_sleep(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: sleep NUMBER[s|m|h|d]...\n");
        return 1;
    }
    double total_sec = 0.0;
    for (int i = 1; i < argc; ++i) {
        char* end = nullptr;
        double val = std::strtod(argv[i], &end);
        if (end == argv[i] || val < 0) {
            std::fprintf(stderr, "sleep: invalid time interval '%s'\n", argv[i]);
            return 1;
        }
        double mult = 1.0;
        if (*end == 'm') mult = 60.0;
        else if (*end == 'h') mult = 3600.0;
        else if (*end == 'd') mult = 86400.0;
        else if (*end != '\0' && *end != 's') {
            std::fprintf(stderr, "sleep: invalid suffix '%s'\n", end);
            return 1;
        }
        total_sec += val * mult;
    }

    timespec ts{};
    ts.tv_sec = static_cast<time_t>(total_sec);
    ts.tv_nsec = static_cast<long>((total_sec - static_cast<double>(ts.tv_sec)) * 1e9);
    while (::nanosleep(&ts, &ts) < 0 && errno == EINTR) {}
    return 0;
}

int cmd_true(int, char**) { return 0; }
int cmd_false(int, char**) { return 1; }

int cmd_id(int argc, char** argv) {
    bool only_user = false;
    bool only_group = false;
    bool print_name = false;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-u") only_user = true;
        else if (arg == "-g") only_group = true;
        else if (arg == "-n") print_name = true;
        else if (arg == "-un" || arg == "-nu") { only_user = true; print_name = true; }
        else if (arg == "-gn" || arg == "-ng") { only_group = true; print_name = true; }
    }

    uid_t uid = ::geteuid();
    gid_t gid = ::getegid();
    passwd* pw = ::getpwuid(uid);
    group* gr = ::getgrgid(gid);

    if (only_user) {
        if (print_name && pw) std::printf("%s\n", pw->pw_name);
        else std::printf("%u\n", uid);
        return 0;
    }
    if (only_group) {
        if (print_name && gr) std::printf("%s\n", gr->gr_name);
        else std::printf("%u\n", gid);
        return 0;
    }

    std::printf("uid=%u(%s) gid=%u(%s)\n",
                uid, pw ? pw->pw_name : "unknown",
                gid, gr ? gr->gr_name : "unknown");
    return 0;
}

int cmd_test(int argc, char** argv) {
    std::string_view prog = argv[0];
    int end_idx = argc;
    if (prog.ends_with("[")) {
        if (argc < 2 || std::string_view(argv[argc - 1]) != "]") {
            std::fprintf(stderr, "[: missing ']'\n");
            return 2;
        }
        end_idx = argc - 1;
    }

    std::vector<std::string_view> args;
    for (int i = 1; i < end_idx; ++i) args.emplace_back(argv[i]);

    bool negate = false;
    if (!args.empty() && args[0] == "!") {
        negate = true;
        args.erase(args.begin());
    }

    auto finish = [&](bool val) { return (negate ? !val : val) ? 0 : 1; };

    if (args.empty()) return finish(false);
    if (args.size() == 1) return finish(!args[0].empty());

    if (args.size() == 2) {
        std::string_view op = args[0];
        std::string val(args[1]);
        if (op == "-z") return finish(val.empty());
        if (op == "-n") return finish(!val.empty());

        struct stat st{};
        if (op == "-L" || op == "-h") {
            return finish(::lstat(val.c_str(), &st) == 0 && S_ISLNK(st.st_mode));
        }
        if (::stat(val.c_str(), &st) < 0) return finish(false);
        if (op == "-e") return finish(true);
        if (op == "-f") return finish(S_ISREG(st.st_mode));
        if (op == "-d") return finish(S_ISDIR(st.st_mode));
        if (op == "-s") return finish(st.st_size > 0);
        if (op == "-r") return finish(::access(val.c_str(), R_OK) == 0);
        if (op == "-w") return finish(::access(val.c_str(), W_OK) == 0);
        if (op == "-x") return finish(::access(val.c_str(), X_OK) == 0);
        return 2;
    }

    if (args.size() == 3) {
        std::string_view a = args[0];
        std::string_view op = args[1];
        std::string_view b = args[2];
        if (op == "=" || op == "==") return finish(a == b);
        if (op == "!=") return finish(a != b);

        long long na = std::strtoll(std::string(a).c_str(), nullptr, 10);
        long long nb = std::strtoll(std::string(b).c_str(), nullptr, 10);
        if (op == "-eq") return finish(na == nb);
        if (op == "-ne") return finish(na != nb);
        if (op == "-lt") return finish(na < nb);
        if (op == "-le") return finish(na <= nb);
        if (op == "-gt") return finish(na > nb);
        if (op == "-ge") return finish(na >= nb);
        return 2;
    }

    return 2;
}