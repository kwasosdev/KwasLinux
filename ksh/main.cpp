#include "ksh.hpp"

#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include <unistd.h>

namespace fs = std::filesystem;

namespace ksh {
int last_status = 0;
std::string script_name = "ksh";
std::vector<std::string> positional_args;
ShellOptions shell_opts;
std::unordered_map<std::string, std::vector<std::string>> shell_arrays;
} // namespace ksh

int main(int argc, char** argv) {
    if (argc > 0 && argv[0]) {
        ksh::script_name = argv[0];
    }

    bool is_login = (argc > 0 && argv[0][0] == '-');
    std::string cmd_string;
    std::string script_file;
    int script_arg_start = argc;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-l" || arg == "--login") {
            is_login = true;
        } else if (arg == "-c" && i + 1 < argc) {
            cmd_string = argv[++i];
            if (i + 1 < argc) {
                ksh::script_name = argv[++i];
                script_arg_start = i + 1;
            }
            break;
        } else if (arg == "-e") {
            ksh::shell_opts.errexit = true;
        } else if (arg == "-u") {
            ksh::shell_opts.nounset = true;
        } else if (arg == "-x") {
            ksh::shell_opts.xtrace = true;
        } else if (!arg.starts_with('-')) {
            script_file = std::string{arg};
            ksh::script_name = script_file;
            script_arg_start = i + 1;
            break;
        }
    }

    for (int i = script_arg_start; i < argc; ++i) {
        ksh::positional_args.emplace_back(argv[i]);
    }

    if (!cmd_string.empty()) {
        ksh::execute_script_text(cmd_string);
        return ksh::last_status;
    }

    if (!script_file.empty()) {
        ksh::source_file(script_file);
        return ksh::last_status;
    }

    if (is_login) {
        ksh::source_file("/etc/profile");
        if (const char* home = std::getenv("HOME")) {
            if (::chdir(home) < 0) {}
            ksh::source_file(fs::path(home) / ".kshrc");
        }
    }

    ksh::load_history();

    ::signal(SIGINT, SIG_IGN);
    ::signal(SIGQUIT, SIG_IGN);

    std::string line;
    while (ksh::read_line_interactive(line)) {
        ksh::execute_line(line);
    }

    ksh::save_history();
    return ksh::last_status;
}
