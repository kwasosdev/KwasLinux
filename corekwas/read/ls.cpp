#include "corekwas.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

struct EntryInfo {
    std::string name;
    mode_t mode = 0;
    off_t size = 0;
};

size_t get_term_width() {
    winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return ws.ws_col;
    }
    if (const char* env_cols = std::getenv("COLUMNS")) {
        int c = std::atoi(env_cols);
        if (c > 0) return static_cast<size_t>(c);
    }
    return 80;
}

std::string format_perms(mode_t m) {
    std::string p(10, '-');
    if (S_ISDIR(m)) p[0] = 'd';
    else if (S_ISLNK(m)) p[0] = 'l';
    else if (S_ISCHR(m)) p[0] = 'c';
    else if (S_ISBLK(m)) p[0] = 'b';
    else if (S_ISFIFO(m)) p[0] = 'p';
    else if (S_ISSOCK(m)) p[0] = 's';

    if (m & S_IRUSR) p[1] = 'r';
    if (m & S_IWUSR) p[2] = 'w';
    if (m & S_IXUSR) p[3] = 'x';
    if (m & S_IRGRP) p[4] = 'r';
    if (m & S_IWGRP) p[5] = 'w';
    if (m & S_IXGRP) p[6] = 'x';
    if (m & S_IROTH) p[7] = 'r';
    if (m & S_IWOTH) p[8] = 'w';
    if (m & S_IXOTH) p[9] = 'x';
    return p;
}

void print_colored(const std::string& name, mode_t m) {
    if (S_ISDIR(m)) {
        std::printf("\033[1;34m%s\033[0m", name.c_str());
    } else if (S_ISLNK(m)) {
        std::printf("\033[1;36m%s\033[0m", name.c_str());
    } else if (S_ISCHR(m) || S_ISBLK(m)) {
        std::printf("\033[1;33m%s\033[0m", name.c_str());
    } else if (m & (S_IXUSR | S_IXGRP | S_IXOTH)) {
        std::printf("\033[1;32m%s\033[0m", name.c_str());
    } else {
        std::printf("%s", name.c_str());
    }
}

void print_columns(const std::vector<EntryInfo>& items) {
    if (items.empty()) return;

    size_t max_len = 0;
    for (const auto& item : items) {
        if (item.name.size() > max_len) {
            max_len = item.name.size();
        }
    }

    constexpr size_t gap = 2;
    size_t col_width = max_len + gap;
    size_t term_width = get_term_width();

    size_t num_cols = (term_width + gap) / col_width;
    if (num_cols == 0) num_cols = 1;
    if (num_cols > items.size()) num_cols = items.size();

    size_t num_rows = (items.size() + num_cols - 1) / num_cols;
    num_cols = (items.size() + num_rows - 1) / num_rows;

    for (size_t r = 0; r < num_rows; ++r) {
        for (size_t c = 0; c < num_cols; ++c) {
            size_t idx = c * num_rows + r;
            if (idx >= items.size()) break;

            print_colored(items[idx].name, items[idx].mode);

            bool has_next = (c + 1 < num_cols) && ((c + 1) * num_rows + r < items.size());
            if (has_next) {
                size_t pad = col_width - items[idx].name.size();
                for (size_t s = 0; s < pad; ++s) {
                    std::putchar(' ');
                }
            }
        }
        std::putchar('\n');
    }
}

} // namespace

int cmd_ls(int argc, char** argv) {
    bool show_all = false;
    bool long_fmt = false;
    bool one_line = !::isatty(STDOUT_FILENO);
    std::vector<std::string> targets;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'a') show_all = true;
                else if (arg[j] == 'l') long_fmt = true;
                else if (arg[j] == '1') one_line = true;
            }
        } else {
            targets.emplace_back(arg);
        }
    }
    if (targets.empty()) targets.emplace_back(".");

    int ret = 0;
    for (size_t t = 0; t < targets.size(); ++t) {
        const auto& path = targets[t];
        struct stat st{};
        if (::lstat(path.c_str(), &st) < 0) {
            std::fprintf(stderr, "ls: cannot access '%s': %s\n", path.c_str(), std::strerror(errno));
            ret = 1;
            continue;
        }

        // Разыменовываем симлинк на директорию (кроме `ls -l /sbin` без `/` на конце)
        if (S_ISLNK(st.st_mode) && (!long_fmt || path.ends_with('/'))) {
            struct stat target_st{};
            if (::stat(path.c_str(), &target_st) == 0 && S_ISDIR(target_st.st_mode)) {
                st = target_st;
            }
        }

        if (!S_ISDIR(st.st_mode)) {
            if (long_fmt) {
                std::printf("%s %8lld ", format_perms(st.st_mode).c_str(), static_cast<long long>(st.st_size));
            }
            print_colored(path, st.st_mode);
            if (S_ISLNK(st.st_mode) && long_fmt) {
                char link_buf[512]{};
                ssize_t len = ::readlink(path.c_str(), link_buf, sizeof(link_buf) - 1);
                if (len > 0) std::printf(" -> %s", link_buf);
            }
            std::printf("\n");
            continue;
        }

        if (targets.size() > 1) {
            if (t > 0) std::printf("\n");
            std::printf("%s:\n", path.c_str());
        }

        std::vector<EntryInfo> items;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(path, ec)) {
            std::string name = entry.path().filename().string();
            if (!show_all && name.starts_with('.')) continue;

            fs::path full = fs::path(path) / name;
            struct stat est{};
            ::lstat(full.c_str(), &est);
            items.push_back({std::move(name), est.st_mode, est.st_size});
        }
        if (ec) {
            std::fprintf(stderr, "ls: %s: %s\n", path.c_str(), ec.message().c_str());
            ret = 1;
            continue;
        }

        std::sort(items.begin(), items.end(), [](const EntryInfo& a, const EntryInfo& b) {
            return a.name < b.name;
        });

        if (long_fmt) {
            for (const auto& item : items) {
                std::printf("%s %8lld ", format_perms(item.mode).c_str(), static_cast<long long>(item.size));
                print_colored(item.name, item.mode);
                if (S_ISLNK(item.mode)) {
                    fs::path full = fs::path(path) / item.name;
                    char link_buf[512]{};
                    ssize_t len = ::readlink(full.c_str(), link_buf, sizeof(link_buf) - 1);
                    if (len > 0) std::printf(" -> %s", link_buf);
                }
                std::printf("\n");
            }
        } else if (one_line) {
            for (const auto& item : items) {
                print_colored(item.name, item.mode);
                std::putchar('\n');
            }
        } else {
            print_columns(items);
        }
    }
    return ret;
}
