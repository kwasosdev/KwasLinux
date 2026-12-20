#include "ksh.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fnmatch.h>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace ksh {
namespace {

std::unordered_map<std::string, std::string> shell_functions;

enum class ControlFlow {
    Normal,
    Break,
    Continue,
    Return
};

ControlFlow flow_state = ControlFlow::Normal;
int return_code = 0;

std::string trim_ws(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return std::string(s);
}

bool starts_with_kw(std::string_view line, std::string_view kw) noexcept {
    if (!line.starts_with(kw)) return false;
    if (line.size() == kw.size()) return true;
    char next = line[kw.size()];
    return next == ' ' || next == '\t';
}

std::vector<std::string> preprocess_script_lines(std::string_view script) {
    std::vector<std::string> raw_lines;
    size_t pos = 0;
    while (pos <= script.size()) {
        auto nl = script.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
                                    ? script.substr(pos)
                                    : script.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        raw_lines.emplace_back(line);
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }

    std::vector<std::string> joined;
    std::string acc;
    bool in_array_lit = false;

    for (size_t i = 0; i < raw_lines.size(); ++i) {
        std::string cur = raw_lines[i];
        std::string tr = trim_ws(cur);
        if (!in_array_lit && acc.empty() && (tr.empty() || tr.starts_with('#'))) {
            continue;
        }

        if (!cur.empty() && cur.back() == '\\') {
            cur.pop_back();
            acc += cur;
            continue;
        }

        acc += cur;
        std::string acc_trim = trim_ws(acc);

        if (!in_array_lit && acc_trim.find("=(") != std::string::npos && !acc_trim.ends_with(')')) {
            in_array_lit = true;
            acc.push_back(' ');
            continue;
        }
        if (in_array_lit) {
            if (acc_trim.ends_with(')')) {
                in_array_lit = false;
                joined.push_back(std::move(acc));
                acc.clear();
            } else {
                acc.push_back(' ');
            }
            continue;
        }

        joined.push_back(std::move(acc));
        acc.clear();
    }
    if (!acc.empty()) joined.push_back(std::move(acc));
    return joined;
}

bool apply_redirections(const std::vector<Redirect>& redirs) {
    for (const auto& r : redirs) {
        if (r.is_heredoc) {
            int pfd[2];
            if (::pipe(pfd) < 0) return false;
            if (!r.heredoc_body.empty()) {
                ssize_t w = ::write(pfd[1], r.heredoc_body.data(), r.heredoc_body.size());
                (void)w;
            }
            ::close(pfd[1]);
            ::dup2(pfd[0], STDIN_FILENO);
            ::close(pfd[0]);
            continue;
        }

        if (r.src_fd == 2 && r.target == "&1") {
            ::dup2(STDOUT_FILENO, STDERR_FILENO);
            continue;
        }
        if (r.src_fd == 1 && r.target == "&2") {
            ::dup2(STDERR_FILENO, STDOUT_FILENO);
            continue;
        }

        int flags = (r.src_fd == 0)
                        ? O_RDONLY
                        : (O_WRONLY | O_CREAT | (r.append ? O_APPEND : O_TRUNC));
        int fd = ::open(r.target.c_str(), flags, 0644);
        if (fd < 0) {
            std::fprintf(stderr, "ksh: %s: %s\n", r.target.c_str(), std::strerror(errno));
            return false;
        }

        if (r.src_fd == -1) {
            ::dup2(fd, STDOUT_FILENO);
            ::dup2(fd, STDERR_FILENO);
        } else {
            ::dup2(fd, r.src_fd);
        }
        ::close(fd);
    }
    return true;
}

void apply_assignments(const std::vector<std::string>& assigns, bool export_env) {
    for (const auto& kv : assigns) {
        auto eq = kv.find('=');
        if (eq == std::string::npos) continue;
        std::string name = kv.substr(0, eq);
        std::string rhs = kv.substr(eq + 1);

        if (rhs.starts_with('(') && rhs.ends_with(')')) {
            std::string inner = rhs.substr(1, rhs.size() - 2);
            auto elems = tokenize(inner);
            std::vector<std::string> expanded_elems;
            for (const auto& el : elems) {
                auto lst = expand_word_list(el);
                expanded_elems.insert(expanded_elems.end(), lst.begin(), lst.end());
            }
            shell_arrays[name] = std::move(expanded_elems);
            continue;
        }

        std::string val = expand_word(rhs);
        (void)export_env;
        ::setenv(name.c_str(), val.c_str(), 1);
    }
}

int run_pipeline_cmds(std::vector<Command>& pipeline, bool negate, bool background) {
    if (pipeline.empty()) return 0;

    if (pipeline.size() == 1 && pipeline[0].args.empty() && pipeline[0].redirs.empty()) {
        apply_assignments(pipeline[0].assignments, false);
        return 0;
    }

    if (pipeline.size() == 1 && !pipeline[0].args.empty()) {
        auto fn_it = shell_functions.find(pipeline[0].args[0]);
        if (fn_it != shell_functions.end()) {
            auto saved_args = positional_args;
            std::string saved_name = script_name;
            script_name = pipeline[0].args[0];
            positional_args.assign(pipeline[0].args.begin() + 1, pipeline[0].args.end());

            execute_script_text(fn_it->second);

            positional_args = std::move(saved_args);
            script_name = std::move(saved_name);
            int rc = (flow_state == ControlFlow::Return) ? return_code : last_status;
            if (flow_state == ControlFlow::Return) flow_state = ControlFlow::Normal;
            return negate ? (rc == 0 ? 1 : 0) : rc;
        }
    }

    if (pipeline.size() == 1 && !pipeline[0].args.empty() && is_builtin(pipeline[0].args[0]) && !background) {
        if (shell_opts.xtrace) {
            std::fprintf(stderr, "+ %s\n", pipeline[0].args[0].c_str());
        }

        int saved_in  = ::fcntl(STDIN_FILENO,  F_DUPFD_CLOEXEC, 10);
        int saved_out = ::fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 10);
        int saved_err = ::fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 10);

        int rc = 1;
        if (apply_redirections(pipeline[0].redirs)) {
            rc = run_builtin(pipeline[0]);
        }

        if (saved_in >= 0)  { ::dup2(saved_in, STDIN_FILENO);   ::close(saved_in); }
        if (saved_out >= 0) { ::dup2(saved_out, STDOUT_FILENO); ::close(saved_out); }
        if (saved_err >= 0) { ::dup2(saved_err, STDERR_FILENO); ::close(saved_err); }

        return negate ? (rc == 0 ? 1 : 0) : rc;
    }

    size_t n = pipeline.size();
    std::vector<pid_t> pids;
    pids.reserve(n);

    int prev_read_fd = -1;
    for (size_t i = 0; i < n; ++i) {
        int pipefd[2] = {-1, -1};
        if (i + 1 < n && ::pipe(pipefd) < 0) {
            std::perror("ksh: pipe");
            if (prev_read_fd != -1) ::close(prev_read_fd);
            return 1;
        }

        if (shell_opts.xtrace && !pipeline[i].args.empty()) {
            std::fprintf(stderr, "+");
            for (const auto& a : pipeline[i].args) std::fprintf(stderr, " %s", a.c_str());
            std::fprintf(stderr, "\n");
        }

        pid_t pid = ::fork();
        if (pid < 0) {
            std::perror("ksh: fork");
            if (prev_read_fd != -1) ::close(prev_read_fd);
            if (pipefd[0] != -1) { ::close(pipefd[0]); ::close(pipefd[1]); }
            return 1;
        }

        if (pid == 0) {
            ::signal(SIGINT, SIG_DFL);
            ::signal(SIGQUIT, SIG_DFL);

            if (prev_read_fd != -1) {
                ::dup2(prev_read_fd, STDIN_FILENO);
                ::close(prev_read_fd);
            }
            if (pipefd[1] != -1) {
                ::close(pipefd[0]);
                ::dup2(pipefd[1], STDOUT_FILENO);
                ::close(pipefd[1]);
            }

            apply_assignments(pipeline[i].assignments, true);

            if (!apply_redirections(pipeline[i].redirs)) {
                ::_exit(1);
            }

            if (pipeline[i].args.empty()) {
                ::_exit(0);
            }

            if (is_builtin(pipeline[i].args[0])) {
                ::_exit(run_builtin(pipeline[i]));
            }

            std::vector<char*> argv;
            argv.reserve(pipeline[i].args.size() + 1);
            for (auto& s : pipeline[i].args) argv.push_back(s.data());
            argv.push_back(nullptr);

            ::execvp(argv[0], argv.data());
            if (errno == ENOEXEC) {
                std::vector<char*> sh_argv;
                sh_argv.push_back(const_cast<char*>("/bin/ksh"));
                for (auto& s : pipeline[i].args) sh_argv.push_back(s.data());
                sh_argv.push_back(nullptr);
                ::execv("/bin/ksh", sh_argv.data());
            }

            std::fprintf(stderr, "ksh: %s: %s\n", argv[0], std::strerror(errno));
            ::_exit(errno == ENOENT ? 127 : 126);
        }

        pids.push_back(pid);
        if (prev_read_fd != -1) ::close(prev_read_fd);
        if (pipefd[1] != -1) ::close(pipefd[1]);
        prev_read_fd = pipefd[0];
    }

    if (background) {
        return 0;
    }

    int final_rc = 0;
    int pipe_fail_rc = 0;
    for (size_t i = 0; i < pids.size(); ++i) {
        int status = 0;
        while (::waitpid(pids[i], &status, 0) < 0 && errno == EINTR) {}
        int rc = 0;
        if (WIFEXITED(status)) rc = WEXITSTATUS(status);
        else if (WIFSIGNALED(status)) rc = 128 + WTERMSIG(status);

        if (rc != 0) pipe_fail_rc = rc;
        if (i + 1 == pids.size()) final_rc = rc;
    }

    int res = (shell_opts.pipefail && pipe_fail_rc != 0) ? pipe_fail_rc : final_rc;
    return negate ? (res == 0 ? 1 : 0) : res;
}

int execute_command_list(std::string_view line, const std::string* heredoc_body = nullptr) {
    auto tokens = tokenize(line);
    if (tokens.empty()) return last_status;

    std::vector<std::string> seg;
    std::string next_op;
    bool has_op = false;
    int status = last_status;

    auto run_seg = [&](bool bg) {
        if (seg.empty()) return;
        bool negate = false;
        if (seg[0] == "!") {
            negate = true;
            seg.erase(seg.begin());
        }
        auto pipeline = parse_pipeline(seg);
        seg.clear();

        if (heredoc_body && !pipeline.empty()) {
            pipeline[0].redirs.push_back({0, {}, false, true, *heredoc_body});
        }

        if (!has_op || next_op == ";" ||
            (next_op == "&&" && status == 0) ||
            (next_op == "||" && status != 0)) {
            status = run_pipeline_cmds(pipeline, negate, bg);
            last_status = status;
        }
    };

    for (size_t i = 0; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (t == "<<" && i + 1 < tokens.size()) {
            ++i;
            continue;
        }
        if (t == ";" || t == "&&" || t == "||" || t == "&") {
            run_seg(t == "&");
            next_op = t;
            has_op = true;
        } else {
            seg.push_back(t);
        }
    }
    run_seg(false);
    return status;
}

size_t find_block_end(const std::vector<std::string>& lines, size_t start_idx,
                      const std::string& open_kw, const std::string& close_kw) {
    int depth = 1;
    for (size_t i = start_idx + 1; i < lines.size(); ++i) {
        std::string tr = trim_ws(lines[i]);
        if (open_kw != "if" && (starts_with_kw(tr, "for") || starts_with_kw(tr, "while") || starts_with_kw(tr, "until"))) {
            ++depth;
        } else if (open_kw == "if" && starts_with_kw(tr, "if")) {
            ++depth;
        } else if (open_kw == "case" && starts_with_kw(tr, "case")) {
            ++depth;
        }
        if (tr == close_kw || starts_with_kw(tr, close_kw) || tr.starts_with(close_kw + ";")) {
            --depth;
            if (depth == 0) return i;
        }
    }
    return lines.size();
}

void execute_lines_block(const std::vector<std::string>& lines, size_t begin, size_t end) {
    for (size_t i = begin; i < end && flow_state == ControlFlow::Normal; ++i) {
        std::string line = trim_ws(lines[i]);
        if (line.empty() || line.starts_with('#')) continue;

        if (line == "break") {
            flow_state = ControlFlow::Break;
            return;
        }
        if (line == "continue") {
            flow_state = ControlFlow::Continue;
            return;
        }
        if (starts_with_kw(line, "return")) {
            std::string arg = trim_ws(line.substr(6));
            return_code = arg.empty() ? last_status : std::atoi(expand_word(arg).c_str());
            last_status = return_code;
            flow_state = ControlFlow::Return;
            return;
        }

        if ((line.find("()") != std::string::npos && line.ends_with('{')) ||
            (starts_with_kw(line, "function") && line.ends_with('{'))) {
            std::string fname;
            if (starts_with_kw(line, "function")) {
                std::string rest = trim_ws(line.substr(8, line.size() - 9));
                if (rest.ends_with("()")) rest.resize(rest.size() - 2);
                fname = trim_ws(rest);
            } else {
                auto p = line.find("()");
                fname = trim_ws(line.substr(0, p));
            }

            int brace_depth = 1;
            size_t fn_end = i + 1;
            std::string body;
            while (fn_end < end) {
                std::string bl = trim_ws(lines[fn_end]);
                for (char ch : bl) {
                    if (ch == '{') ++brace_depth;
                    else if (ch == '}') --brace_depth;
                }
                if (brace_depth <= 0) break;
                body += lines[fn_end] + "\n";
                ++fn_end;
            }
            shell_functions[fname] = std::move(body);
            i = fn_end;
            continue;
        }

        if (starts_with_kw(line, "if")) {
            size_t fi_idx = find_block_end(lines, i, "if", "fi");

            struct Branch {
                std::string cond;
                std::vector<std::string> body;
            };
            std::vector<Branch> branches;

            std::string cur_cond = line.substr(2);
            if (auto semi = cur_cond.rfind("; then"); semi != std::string::npos) {
                cur_cond.resize(semi);
            }
            Branch cur_branch{trim_ws(cur_cond), {}};
            bool in_cond = (line.find("then") == std::string::npos);
            int nested_if = 0;

            for (size_t k = i + 1; k < fi_idx; ++k) {
                std::string tr = trim_ws(lines[k]);
                if (starts_with_kw(tr, "if")) ++nested_if;
                if (nested_if > 0) {
                    if (tr == "fi" || tr.starts_with("fi;")) --nested_if;
                    cur_branch.body.push_back(lines[k]);
                    continue;
                }

                if (in_cond) {
                    if (tr == "then") {
                        in_cond = false;
                    } else {
                        cur_branch.cond += " " + tr;
                    }
                    continue;
                }

                if (starts_with_kw(tr, "elif")) {
                    branches.push_back(std::move(cur_branch));
                    std::string ec = tr.substr(4);
                    if (auto semi = ec.rfind("; then"); semi != std::string::npos) ec.resize(semi);
                    cur_branch = Branch{trim_ws(ec), {}};
                    in_cond = (tr.find("then") == std::string::npos);
                } else if (tr == "else") {
                    branches.push_back(std::move(cur_branch));
                    cur_branch = Branch{"", {}};
                } else {
                    cur_branch.body.push_back(lines[k]);
                }
            }
            branches.push_back(std::move(cur_branch));

            bool saved_errexit = shell_opts.errexit;
            for (const auto& br : branches) {
                if (br.cond.empty()) {
                    execute_lines_block(br.body, 0, br.body.size());
                    break;
                }
                shell_opts.errexit = false;
                int cond_rc = execute_command_list(br.cond);
                shell_opts.errexit = saved_errexit;
                if (cond_rc == 0) {
                    execute_lines_block(br.body, 0, br.body.size());
                    break;
                }
            }

            i = fi_idx;
            if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) return;
            continue;
        }

        if (starts_with_kw(line, "for")) {
            size_t done_idx = find_block_end(lines, i, "for", "done");
            std::string header = trim_ws(line.substr(3));
            if (auto semi = header.rfind("; do"); semi != std::string::npos) header.resize(semi);

            auto in_pos = header.find(" in ");
            std::string var_name;
            std::vector<std::string> items;
            if (in_pos != std::string::npos) {
                var_name = trim_ws(header.substr(0, in_pos));
                std::string list_str = trim_ws(header.substr(in_pos + 4));
                for (const auto& tok : tokenize(list_str)) {
                    auto exp = expand_word_list(tok);
                    items.insert(items.end(), exp.begin(), exp.end());
                }
            } else {
                var_name = trim_ws(header);
                items = positional_args;
            }

            size_t body_start = i + 1;
            if (body_start < done_idx && trim_ws(lines[body_start]) == "do") ++body_start;

            for (const auto& val : items) {
                ::setenv(var_name.c_str(), val.c_str(), 1);
                execute_lines_block(lines, body_start, done_idx);
                if (flow_state == ControlFlow::Break) {
                    flow_state = ControlFlow::Normal;
                    break;
                }
                if (flow_state == ControlFlow::Continue) {
                    flow_state = ControlFlow::Normal;
                    continue;
                }
                if (flow_state == ControlFlow::Return) break;
                if (shell_opts.errexit && last_status != 0) break;
            }

            i = done_idx;
            if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) return;
            continue;
        }

        if (starts_with_kw(line, "while") || starts_with_kw(line, "until")) {
            bool is_until = starts_with_kw(line, "until");
            size_t done_idx = find_block_end(lines, i, is_until ? "until" : "while", "done");

            std::string cond = line.substr(5);
            if (auto semi = cond.rfind("; do"); semi != std::string::npos) cond.resize(semi);
            cond = trim_ws(cond);

            size_t body_start = i + 1;
            if (body_start < done_idx && trim_ws(lines[body_start]) == "do") ++body_start;

            bool saved_errexit = shell_opts.errexit;
            for (;;) {
                shell_opts.errexit = false;
                int cond_rc = execute_command_list(cond);
                shell_opts.errexit = saved_errexit;

                bool ok = is_until ? (cond_rc != 0) : (cond_rc == 0);
                if (!ok) break;

                execute_lines_block(lines, body_start, done_idx);
                if (flow_state == ControlFlow::Break) {
                    flow_state = ControlFlow::Normal;
                    break;
                }
                if (flow_state == ControlFlow::Continue) {
                    flow_state = ControlFlow::Normal;
                    continue;
                }
                if (flow_state == ControlFlow::Return) break;
                if (shell_opts.errexit && last_status != 0) break;
            }

            i = done_idx;
            if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) return;
            continue;
        }

        if (starts_with_kw(line, "case")) {
            size_t esac_idx = find_block_end(lines, i, "case", "esac");
            std::string rest = trim_ws(line.substr(4));
            if (rest.ends_with(" in")) rest.resize(rest.size() - 3);
            std::string word = expand_word(trim_ws(rest));

            bool matched_branch = false;
            std::vector<std::string> cur_pats;
            std::vector<std::string> cur_body;
            bool collecting = false;

            auto check_and_run = [&]() {
                if (matched_branch || cur_pats.empty()) return;
                for (const auto& pat : cur_pats) {
                    std::string exp_pat = expand_word(pat);
                    if (exp_pat == "*" || ::fnmatch(exp_pat.c_str(), word.c_str(), 0) == 0) {
                        matched_branch = true;
                        execute_lines_block(cur_body, 0, cur_body.size());
                        break;
                    }
                }
            };

            for (size_t k = i + 1; k < esac_idx; ++k) {
                std::string tr = trim_ws(lines[k]);
                if (tr.empty() || tr.starts_with('#')) continue;

                if (!collecting) {
                    auto rp = tr.find(')');
                    if (rp != std::string::npos) {
                        std::string pat_list = tr.substr(0, rp);
                        cur_pats.clear();
                        size_t p = 0;
                        while (p <= pat_list.size()) {
                            auto bar = pat_list.find('|', p);
                            std::string single = (bar == std::string::npos)
                                                     ? pat_list.substr(p)
                                                     : pat_list.substr(p, bar - p);
                            cur_pats.push_back(trim_ws(single));
                            if (bar == std::string::npos) break;
                            p = bar + 1;
                        }
                        cur_body.clear();
                        collecting = true;
                        std::string after = trim_ws(tr.substr(rp + 1));
                        if (!after.empty()) {
                            if (after.ends_with(";;")) {
                                after.resize(after.size() - 2);
                                if (!trim_ws(after).empty()) cur_body.push_back(after);
                                check_and_run();
                                collecting = false;
                            } else {
                                cur_body.push_back(after);
                            }
                        }
                    }
                } else {
                    if (tr == ";;") {
                        check_and_run();
                        collecting = false;
                    } else if (tr.ends_with(";;")) {
                        std::string sub = tr.substr(0, tr.size() - 2);
                        if (!trim_ws(sub).empty()) cur_body.push_back(sub);
                        check_and_run();
                        collecting = false;
                    } else {
                        cur_body.push_back(lines[k]);
                    }
                }
            }

            i = esac_idx;
            if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) return;
            continue;
        }

        auto hd_pos = line.find("<<");
        if (hd_pos != std::string::npos) {
            std::string after_hd = trim_ws(line.substr(hd_pos + 2));
            bool quoted_eof = false;
            if ((after_hd.starts_with('\'') && after_hd.ends_with('\'')) ||
                (after_hd.starts_with('"') && after_hd.ends_with('"'))) {
                quoted_eof = true;
                after_hd = after_hd.substr(1, after_hd.size() - 2);
            }
            std::string eof_marker = after_hd;
            std::string hd_body;
            size_t k = i + 1;
            while (k < end) {
                if (trim_ws(lines[k]) == eof_marker) break;
                hd_body += quoted_eof ? lines[k] : expand_word(lines[k]);
                hd_body.push_back('\n');
                ++k;
            }
            execute_command_list(line, &hd_body);
            i = k;
            if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) return;
            continue;
        }

        execute_command_list(line);
        if (shell_opts.errexit && last_status != 0 && flow_state == ControlFlow::Normal) {
            return;
        }
    }
}

} // namespace

void execute_line(std::string_view line) {
    execute_script_text(line);
}

void execute_script_text(std::string_view script) {
    auto lines = preprocess_script_lines(script);
    execute_lines_block(lines, 0, lines.size());
}

void source_file(const fs::path& path) {
    std::ifstream file(path);
    if (!file) return;
    std::stringstream ss;
    ss << file.rdbuf();
    execute_script_text(ss.str());
}

std::string capture_command_output(std::string_view cmd) {
    int pfd[2];
    if (::pipe(pfd) < 0) return {};

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pfd[0]);
        ::close(pfd[1]);
        return {};
    }

    if (pid == 0) {
        ::close(pfd[0]);
        ::dup2(pfd[1], STDOUT_FILENO);
        ::close(pfd[1]);
        execute_script_text(cmd);
        ::_exit(last_status);
    }

    ::close(pfd[1]);
    std::string out;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(pfd[0], buf, sizeof(buf));
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        out.append(buf, static_cast<size_t>(n));
    }
    ::close(pfd[0]);

    int st = 0;
    while (::waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(st)) last_status = WEXITSTATUS(st);

    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();
    }
    return out;
}

} // namespace ksh
