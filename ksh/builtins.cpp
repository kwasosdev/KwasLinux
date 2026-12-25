#include "ksh.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <regex.h>
#include <string>
#include <string_view>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace ksh {
namespace {

std::string prev_pwd;

bool eval_single_cond(const std::vector<std::string>& expr) {
    if (expr.empty()) return false;
    if (expr.size() == 1) return !expr[0].empty();

    if (expr.size() == 2) {
        const auto& op = expr[0];
        const auto& val = expr[1];
        if (op == "!") return val.empty();
        if (op == "-z") return val.empty();
        if (op == "-n") return !val.empty();

        struct stat st{};
        if (op == "-L" || op == "-h") {
            return ::lstat(val.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
        }
        if (::stat(val.c_str(), &st) < 0) return false;
        if (op == "-e" || op == "-a") return true;
        if (op == "-f") return S_ISREG(st.st_mode);
        if (op == "-d") return S_ISDIR(st.st_mode);
        if (op == "-s") return st.st_size > 0;
        if (op == "-r") return ::access(val.c_str(), R_OK) == 0;
        if (op == "-w") return ::access(val.c_str(), W_OK) == 0;
        if (op == "-x") return ::access(val.c_str(), X_OK) == 0;
        return false;
    }

    if (expr.size() == 3) {
        const auto& a = expr[0];
        const auto& op = expr[1];
        const auto& b = expr[2];

        if (op == "=" || op == "==") return a == b;
        if (op == "!=") return a != b;
        if (op == "<") return a < b;
        if (op == ">") return a > b;
        if (op == "=~") {
            regex_t re{};
            if (::regcomp(&re, b.c_str(), REG_EXTENDED | REG_NOSUB) != 0) return false;
            int rc = ::regexec(&re, a.c_str(), 0, nullptr, 0);
            ::regfree(&re);
            return rc == 0;
        }

        long long na = std::strtoll(a.c_str(), nullptr, 10);
        long long nb = std::strtoll(b.c_str(), nullptr, 10);
        if (op == "-eq") return na == nb;
        if (op == "-ne") return na != nb;
        if (op == "-lt") return na < nb;
        if (op == "-le") return na <= nb;
        if (op == "-gt") return na > nb;
        if (op == "-ge") return na >= nb;
    }
    return false;
}

int eval_test_tokens(const std::vector<std::string>& tokens) {
    if (tokens.empty()) return 1;

    std::vector<std::string> cur;
    bool result = false;
    std::string pending_logic;
    bool has_result = false;
    bool negate_next = false;

    auto flush_cur = [&]() {
        bool v = eval_single_cond(cur);
        if (negate_next) {
            v = !v;
            negate_next = false;
        }
        cur.clear();
        if (!has_result) {
            result = v;
            has_result = true;
        } else if (pending_logic == "and") {
            result = result && v;
        } else if (pending_logic == "or") {
            result = result || v;
        }
    };

    for (size_t i = 0; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (cur.empty() && t == "!") {
            negate_next = !negate_next;
            continue;
        }
        if (t == "&&" || t == "-a") {
            flush_cur();
            pending_logic = "and";
        } else if (t == "||" || t == "-o") {
            flush_cur();
            pending_logic = "or";
        } else {
            cur.push_back(t);
        }
    }
    flush_cur();
    return result ? 0 : 1;
}

} // namespace

bool is_builtin(std::string_view cmd) noexcept {
    return cmd == "cd" || cmd == "pwd" || cmd == "export" ||
           cmd == "unset" || cmd == "clear" || cmd == "history" ||
           cmd == "exit" || cmd == "source" || cmd == "." ||
           cmd == "set" || cmd == "shift" || cmd == "true" ||
           cmd == "false" || cmd == ":" || cmd == "[" ||
           cmd == "test" || cmd == "[[" || cmd == "local" ||
           cmd == "printf";
}

int run_builtin(const Command& cmd) {
    const auto& name = cmd.args[0];

    if (name == ":" || name == "true") return 0;
    if (name == "false") return 1;

    if (name == "[[" || name == "[" || name == "test") {
        std::vector<std::string> expr;
        size_t end = cmd.args.size();
        if (name == "[[") {
            if (end < 2 || cmd.args.back() != "]]") {
                std::fputs("ksh: [[: missing ']]'\n", stderr);
                return 2;
            }
            --end;
        } else if (name == "[") {
            if (end < 2 || cmd.args.back() != "]") {
                std::fputs("ksh: [: missing ']'\n", stderr);
                return 2;
            }
            --end;
        }
        for (size_t i = 1; i < end; ++i) expr.push_back(cmd.args[i]);
        return eval_test_tokens(expr);
    }

    if (name == "source" || name == ".") {
        if (cmd.args.size() < 2) {
            std::fputs("ksh: source: filename argument required\n", stderr);
            return 2;
        }
        source_file(cmd.args[1]);
        return last_status;
    }

    if (name == "set") {
        for (size_t i = 1; i < cmd.args.size(); ++i) {
            std::string_view opt = cmd.args[i];
            if (opt == "--") {
                positional_args.clear();
                for (size_t k = i + 1; k < cmd.args.size(); ++k) {
                    positional_args.push_back(cmd.args[k]);
                }
                break;
            }
            if (opt == "-o" && i + 1 < cmd.args.size()) {
                std::string_view mode = cmd.args[++i];
                if (mode == "pipefail") shell_opts.pipefail = true;
                else if (mode == "errexit") shell_opts.errexit = true;
                else if (mode == "nounset") shell_opts.nounset = true;
                else if (mode == "xtrace") shell_opts.xtrace = true;
                continue;
            }
            if (opt == "+o" && i + 1 < cmd.args.size()) {
                std::string_view mode = cmd.args[++i];
                if (mode == "pipefail") shell_opts.pipefail = false;
                else if (mode == "errexit") shell_opts.errexit = false;
                else if (mode == "nounset") shell_opts.nounset = false;
                else if (mode == "xtrace") shell_opts.xtrace = false;
                continue;
            }
            if ((opt.starts_with('-') || opt.starts_with('+')) && opt.size() > 1) {
                bool enable = (opt[0] == '-');
                for (size_t j = 1; j < opt.size(); ++j) {
                    if (opt[j] == 'e') shell_opts.errexit = enable;
                    else if (opt[j] == 'u') shell_opts.nounset = enable;
                    else if (opt[j] == 'x') shell_opts.xtrace = enable;
                    else if (opt[j] == 'o' && j + 1 == opt.size() && i + 1 < cmd.args.size()) {
                        std::string_view mode = cmd.args[++i];
                        if (mode == "pipefail") shell_opts.pipefail = enable;
                    }
                }
            }
        }
        return 0;
    }

    if (name == "shift") {
        int n = (cmd.args.size() > 1) ? std::atoi(cmd.args[1].c_str()) : 1;
        if (n < 0 || static_cast<size_t>(n) > positional_args.size()) return 1;
        positional_args.erase(positional_args.begin(), positional_args.begin() + n);
        return 0;
    }

    if (name == "exit") {
        save_history();
        int code = (cmd.args.size() > 1) ? std::atoi(cmd.args[1].c_str()) : last_status;
        std::exit(code);
    }

    if (name == "history") {
        if (cmd.args.size() > 1 && cmd.args[1] == "-c") {
            clear_history();
            return 0;
        }
        const auto& hist = get_history();
        for (size_t i = 0; i < hist.size(); ++i) {
            std::printf("%5zu  %s\n", i + 1, hist[i].c_str());
        }
        return 0;
    }

    if (name == "pwd") {
        std::error_code ec;
        auto p = fs::current_path(ec);
        if (ec) {
            std::fprintf(stderr, "ksh: pwd: %s\n", ec.message().c_str());
            return 1;
        }
        std::printf("%s\n", p.c_str());
        return 0;
    }

    if (name == "cd") {
        std::string target;
        if (cmd.args.size() < 2) {
            const char* home = std::getenv("HOME");
            target = home ? home : "/root";
        } else if (cmd.args[1] == "-") {
            if (prev_pwd.empty()) {
                std::fputs("ksh: cd: OLDPWD not set\n", stderr);
                return 1;
            }
            target = prev_pwd;
            std::printf("%s\n", target.c_str());
        } else {
            target = cmd.args[1];
        }

        std::error_code ec;
        auto old = fs::current_path(ec);
        if (::chdir(target.c_str()) < 0) {
            std::fprintf(stderr, "ksh: cd: %s: %s\n", target.c_str(), std::strerror(errno));
            return 1;
        }
        if (!ec) prev_pwd = old.string();
        return 0;
    }

    if (name == "export" || name == "local") {
        for (size_t i = 1; i < cmd.args.size(); ++i) {
            const auto& kv = cmd.args[i];
            if (auto eq = kv.find('='); eq != std::string::npos) {
                std::string k = kv.substr(0, eq);
                std::string v = kv.substr(eq + 1);
                ::setenv(k.c_str(), v.c_str(), 1);
            }
        }
        return 0;
    }

    if (name == "unset") {
        for (size_t i = 1; i < cmd.args.size(); ++i) {
            ::unsetenv(cmd.args[i].c_str());
            shell_arrays.erase(cmd.args[i]);
        }
        return 0;
    }

    if (name == "clear") {
        std::fputs("\033[2J\033[H", stdout);
        std::fflush(stdout);
        return 0;
    }

    if (name == "printf") {
        if (cmd.args.size() >= 2 && cmd.args[1] == "%s") {
            for (size_t i = 2; i < cmd.args.size(); ++i) std::fputs(cmd.args[i].c_str(), stdout);
            std::fflush(stdout);
            return 0;
        }
        if (cmd.args.size() >= 2 && cmd.args[1] == "%s\\n") {
            for (size_t i = 2; i < cmd.args.size(); ++i) std::printf("%s\n", cmd.args[i].c_str());
            std::fflush(stdout);
            return 0;
        }
        return 1;
    }

    return 0;
}

} // namespace ksh
