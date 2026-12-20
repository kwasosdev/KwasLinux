#include "ksh.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/utsname.h>

namespace fs = std::filesystem;

namespace ksh {
namespace {

constexpr size_t MAX_HISTORY = 500;
std::vector<std::string> cmd_history;

fs::path get_history_path() {
    const char* home = std::getenv("HOME");
    return fs::path(home ? home : "/root") / ".ksh_history";
}

void add_history(const std::string& line) {
    if (line.empty()) return;
    if (!cmd_history.empty() && cmd_history.back() == line) return;
    cmd_history.push_back(line);
    if (cmd_history.size() > MAX_HISTORY) {
        cmd_history.erase(cmd_history.begin());
    }
}

size_t get_term_cols() {
    winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        ::setenv("COLUMNS", std::to_string(ws.ws_col).c_str(), 1);
        if (ws.ws_row > 0) {
            ::setenv("LINES", std::to_string(ws.ws_row).c_str(), 1);
        }
        return ws.ws_col;
    }
    if (const char* env_cols = std::getenv("COLUMNS")) {
        int c = std::atoi(env_cols);
        if (c > 0) return static_cast<size_t>(c);
    }
    return 80;
}

// Запрашивает у терминала текущую колонку курсора (DSR \033[6n).
// Если предыдущая программа не закончила вывод символом '\n', переводит строку.
void ensure_fresh_line() {
    std::fputs("\033[6n", stdout);
    std::fflush(stdout);

    pollfd pfd{STDIN_FILENO, POLLIN, 0};
    if (::poll(&pfd, 1, 40) <= 0) return;

    char buf[32]{};
    size_t len = 0;
    while (len + 1 < sizeof(buf)) {
        if (::poll(&pfd, 1, 15) <= 0) break;
        char ch = 0;
        if (::read(STDIN_FILENO, &ch, 1) != 1) break;
        buf[len++] = ch;
        if (ch == 'R') break;
    }

    int row = 0, col = 0;
    if (std::sscanf(buf, "\033[%d;%dR", &row, &col) == 2 && col > 1) {
        std::fputs("\r\n", stdout);
        std::fflush(stdout);
    }
}

std::string build_prompt(size_t& out_visible_len) {
    const char* user_env = std::getenv("USER");
    std::string user = user_env ? user_env : "root";

    utsname uts{};
    std::string host = (::uname(&uts) == 0) ? uts.nodename : "kwaslinux";

    std::error_code ec;
    std::string cwd = fs::current_path(ec).string();
    const char* home_env = std::getenv("HOME");
    std::string home = home_env ? home_env : "/root";

    if (!home.empty() && cwd == home) {
        cwd = "~";
    } else if (!home.empty() && cwd.starts_with(home + "/")) {
        cwd = "~" + cwd.substr(home.size());
    }

    out_visible_len = user.size() + 1 + host.size() + 1 + cwd.size() + 2;
    return "\033[1;32m" + user + "@" + host + "\033[0m:\033[1;34m" + cwd + "\033[0m# ";
}

} // namespace

void load_history() {
    std::ifstream f(get_history_path());
    if (!f) return;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty()) {
            cmd_history.push_back(std::move(line));
        }
    }
    if (cmd_history.size() > MAX_HISTORY) {
        cmd_history.erase(cmd_history.begin(),
                          cmd_history.begin() + static_cast<long>(cmd_history.size() - MAX_HISTORY));
    }
}

void save_history() {
    std::ofstream f(get_history_path(), std::ios::trunc);
    if (!f) return;
    for (const auto& item : cmd_history) {
        f << item << '\n';
    }
}

void clear_history() {
    cmd_history.clear();
    save_history();
}

const std::vector<std::string>& get_history() {
    return cmd_history;
}

bool read_line_interactive(std::string& out_line) {
    out_line.clear();

    if (!::isatty(STDIN_FILENO)) {
        size_t dummy = 0;
        std::fputs(build_prompt(dummy).c_str(), stdout);
        std::fflush(stdout);
        if (!std::getline(std::cin, out_line)) {
            if (std::cin.eof()) return false;
            std::cin.clear();
        }
        return true;
    }

    termios orig{};
    if (::tcgetattr(STDIN_FILENO, &orig) < 0) {
        size_t dummy = 0;
        std::fputs(build_prompt(dummy).c_str(), stdout);
        std::fflush(stdout);
        return static_cast<bool>(std::getline(std::cin, out_line));
    }

    termios raw = orig;
    raw.c_lflag &= ~(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    ::tcsetattr(STDIN_FILENO, TCSADRAIN, &raw);

    ensure_fresh_line();

    size_t prompt_len = 0;
    std::string prompt = build_prompt(prompt_len);
    std::fputs(prompt.c_str(), stdout);
    std::fflush(stdout);

    size_t cursor = 0;
    size_t prev_cursor_row = 0;
    int hist_idx = static_cast<int>(cmd_history.size());
    std::string draft;

    auto redraw = [&]() {
        size_t cols = get_term_cols();
        if (cols == 0) cols = 80;

        // Возвращаемся на первую строку текущего ввода и очищаем всё ниже
        if (prev_cursor_row > 0) {
            std::fprintf(stdout, "\033[%zuA", prev_cursor_row);
        }
        std::fputs("\r\033[J", stdout);
        std::fputs(prompt.c_str(), stdout);
        std::fputs(out_line.c_str(), stdout);

        size_t total_len = prompt_len + out_line.size();
        // Если текст упёрся ровно в правый край экрана, принудительно переводим строку
        if (total_len > 0 && (total_len % cols) == 0) {
            std::fputs(" \b", stdout);
        }

        size_t end_row = total_len / cols;
        size_t target_pos = prompt_len + cursor;
        size_t target_row = target_pos / cols;
        size_t target_col = target_pos % cols;

        if (end_row > target_row) {
            std::fprintf(stdout, "\033[%zuA", end_row - target_row);
        }
        std::fprintf(stdout, "\r\033[%zuC", target_col);
        if (target_col == 0) {
            std::fputs("\r", stdout);
        }
        prev_cursor_row = target_row;
        std::fflush(stdout);
    };

    bool eof = false;
    for (;;) {
        char c = 0;
        ssize_t n = ::read(STDIN_FILENO, &c, 1);
        if (n <= 0) {
            eof = true;
            break;
        }

        if (c == '\r' || c == '\n') {
            // Переводим курсор в конец многострочного ввода перед новой строкой
            size_t cols = get_term_cols();
            size_t end_row = (prompt_len + out_line.size()) / cols;
            if (end_row > prev_cursor_row) {
                std::fprintf(stdout, "\033[%zuB", end_row - prev_cursor_row);
            }
            std::fputs("\r\n", stdout);
            std::fflush(stdout);
            break;
        }

        if (c == 3) { // Ctrl+C
            std::fputs("^C\r\n", stdout);
            std::fflush(stdout);
            out_line.clear();
            break;
        }

        if (c == 4) { // Ctrl+D
            if (out_line.empty()) {
                std::fputs("\r\n", stdout);
                std::fflush(stdout);
                eof = true;
                break;
            }
            if (cursor < out_line.size()) {
                out_line.erase(cursor, 1);
                redraw();
            }
            continue;
        }

        if (c == 1) { // Ctrl+A (Home)
            if (cursor > 0) {
                cursor = 0;
                redraw();
            }
            continue;
        }

        if (c == 5) { // Ctrl+E (End)
            if (cursor < out_line.size()) {
                cursor = out_line.size();
                redraw();
            }
            continue;
        }

        if (c == 127 || c == 8) { // Backspace
            if (cursor > 0) {
                out_line.erase(cursor - 1, 1);
                --cursor;
                redraw();
            }
            continue;
        }

        if (c == '\x1b') { // Escape-последовательность
            char seq[3]{};
            if (::read(STDIN_FILENO, &seq[0], 1) == 1 && seq[0] == '[') {
                if (::read(STDIN_FILENO, &seq[1], 1) == 1) {
                    if (seq[1] == 'A') { // Стрелка вверх
                        if (hist_idx > 0) {
                            if (hist_idx == static_cast<int>(cmd_history.size())) {
                                draft = out_line;
                            }
                            out_line = cmd_history[--hist_idx];
                            cursor = out_line.size();
                            redraw();
                        }
                    } else if (seq[1] == 'B') { // Стрелка вниз
                        if (hist_idx < static_cast<int>(cmd_history.size())) {
                            ++hist_idx;
                            out_line = (hist_idx == static_cast<int>(cmd_history.size()))
                                           ? draft
                                           : cmd_history[hist_idx];
                            cursor = out_line.size();
                            redraw();
                        }
                    } else if (seq[1] == 'C') { // Стрелка вправо
                        if (cursor < out_line.size()) {
                            ++cursor;
                            redraw();
                        }
                    } else if (seq[1] == 'D') { // Стрелка влево
                        if (cursor > 0) {
                            --cursor;
                            redraw();
                        }
                    } else if (seq[1] == 'H') { // Home
                        cursor = 0;
                        redraw();
                    } else if (seq[1] == 'F') { // End
                        cursor = out_line.size();
                        redraw();
                    } else if (seq[1] >= '1' && seq[1] <= '9') {
                        if (::read(STDIN_FILENO, &seq[2], 1) == 1 && seq[2] == '~') {
                            if (seq[1] == '3' && cursor < out_line.size()) { // Delete
                                out_line.erase(cursor, 1);
                                redraw();
                            } else if (seq[1] == '1' || seq[1] == '7') { // Home
                                cursor = 0;
                                redraw();
                            } else if (seq[1] == '4' || seq[1] == '8') { // End
                                cursor = out_line.size();
                                redraw();
                            }
                        }
                    }
                }
            }
            continue;
        }

        if (static_cast<unsigned char>(c) >= 32) {
            out_line.insert(cursor, 1, c);
            ++cursor;
            redraw();
        }
    }

    ::tcsetattr(STDIN_FILENO, TCSADRAIN, &orig);
    if (eof) return false;

    add_history(out_line);
    return true;
}

} // namespace ksh
