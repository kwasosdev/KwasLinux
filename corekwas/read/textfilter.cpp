#include "corekwas.hpp"

#include <algorithm>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

// --- tr helpers ---
std::string expand_tr_set(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char next = s[++i];
            switch (next) {
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case '\\': out.push_back('\\'); break;
                default: out.push_back(next); break;
            }
            continue;
        }
        if (s.substr(i).starts_with("[:upper:]")) {
            for (char c = 'A'; c <= 'Z'; ++c) out.push_back(c);
            i += 8;
            continue;
        }
        if (s.substr(i).starts_with("[:lower:]")) {
            for (char c = 'a'; c <= 'z'; ++c) out.push_back(c);
            i += 8;
            continue;
        }
        if (s.substr(i).starts_with("[:digit:]")) {
            for (char c = '0'; c <= '9'; ++c) out.push_back(c);
            i += 8;
            continue;
        }
        if (s.substr(i).starts_with("[:space:]")) {
            out += " \t\n\r\v\f";
            i += 8;
            continue;
        }
        if (i + 2 < s.size() && s[i + 1] == '-') {
            unsigned char start = static_cast<unsigned char>(s[i]);
            unsigned char end = static_cast<unsigned char>(s[i + 2]);
            if (start <= end) {
                for (unsigned int c = start; c <= end; ++c) {
                    out.push_back(static_cast<char>(c));
                }
                i += 2;
                continue;
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

// --- cut helpers ---
struct Range {
    size_t start = 1; // 1-based inclusive
    size_t end = SIZE_MAX;
};

std::vector<Range> parse_ranges(std::string_view spec) {
    std::vector<Range> res;
    size_t pos = 0;
    while (pos <= spec.size()) {
        auto comma = spec.find(',', pos);
        std::string_view part = (comma == std::string_view::npos)
                                    ? spec.substr(pos)
                                    : spec.substr(pos, comma - pos);
        if (!part.empty()) {
            auto dash = part.find('-');
            if (dash == std::string_view::npos) {
                size_t v = static_cast<size_t>(std::strtoull(std::string(part).c_str(), nullptr, 10));
                if (v > 0) res.push_back({v, v});
            } else {
                std::string left(part.substr(0, dash));
                std::string right(part.substr(dash + 1));
                size_t s = left.empty() ? 1 : static_cast<size_t>(std::strtoull(left.c_str(), nullptr, 10));
                size_t e = right.empty() ? SIZE_MAX : static_cast<size_t>(std::strtoull(right.c_str(), nullptr, 10));
                if (s > 0 && s <= e) res.push_back({s, e});
            }
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return res;
}

bool in_ranges(size_t idx1, const std::vector<Range>& ranges) {
    for (const auto& r : ranges) {
        if (idx1 >= r.start && idx1 <= r.end) return true;
    }
    return false;
}

} // namespace

int cmd_tr(int argc, char** argv) {
    bool del_mode = false;
    bool squeeze = false;
    bool complement = false;
    std::vector<std::string> sets;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with("-") && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'd') del_mode = true;
                else if (arg[j] == 's') squeeze = true;
                else if (arg[j] == 'c' || arg[j] == 'C') complement = true;
                else {
                    std::fprintf(stderr, "tr: invalid option -- '%c'\n", arg[j]);
                    return 1;
                }
            }
        } else {
            sets.emplace_back(arg);
        }
    }

    if (sets.empty() || (!del_mode && !squeeze && sets.size() < 2)) {
        std::fprintf(stderr, "Usage: tr [-d] [-s] [-c] SET1 [SET2]\n");
        return 1;
    }

    std::string raw1 = expand_tr_set(sets[0]);
    bool in_set1[256]{};
    for (unsigned char c : raw1) in_set1[c] = true;

    std::string set1;
    if (complement) {
        for (int c = 0; c < 256; ++c) {
            if (!in_set1[c]) set1.push_back(static_cast<char>(c));
        }
        std::memset(in_set1, 0, sizeof(in_set1));
        for (unsigned char c : set1) in_set1[c] = true;
    } else {
        set1 = std::move(raw1);
    }

    std::string set2 = (sets.size() >= 2) ? expand_tr_set(sets[1]) : "";
    bool in_set2[256]{};
    for (unsigned char c : set2) in_set2[c] = true;

    unsigned char map_tbl[256];
    for (int i = 0; i < 256; ++i) map_tbl[i] = static_cast<unsigned char>(i);

    if (!del_mode && !set2.empty()) {
        for (size_t i = 0; i < set1.size(); ++i) {
            unsigned char from = static_cast<unsigned char>(set1[i]);
            unsigned char to = static_cast<unsigned char>(i < set2.size() ? set2[i] : set2.back());
            map_tbl[from] = to;
        }
    }

    int prev_out = -1;
    int ch = 0;
    while ((ch = std::getchar()) != EOF) {
        unsigned char uc = static_cast<unsigned char>(ch);
        if (del_mode && in_set1[uc]) {
            continue;
        }
        unsigned char out_c = (!del_mode && !set2.empty()) ? map_tbl[uc] : uc;
        if (squeeze) {
            bool should_sq = del_mode ? in_set2[out_c] : (set2.empty() ? in_set1[out_c] : in_set2[out_c]);
            if (should_sq && static_cast<int>(out_c) == prev_out) {
                continue;
            }
        }
        std::putchar(out_c);
        prev_out = out_c;
    }
    return 0;
}

int cmd_cut(int argc, char** argv) {
    char mode = 0; // 'f', 'c', 'b'
    char delim = '\t';
    bool only_delim = false;
    std::string list_spec;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-s") {
            only_delim = true;
        } else if ((arg == "-d" || arg == "-f" || arg == "-c" || arg == "-b") && i + 1 < argc) {
            char opt = arg[1];
            std::string_view val = argv[++i];
            if (opt == 'd') delim = val.empty() ? '\0' : val[0];
            else { mode = opt; list_spec = val; }
        } else if (arg.starts_with("-d") && arg.size() > 2) {
            delim = arg[2];
        } else if ((arg.starts_with("-f") || arg.starts_with("-c") || arg.starts_with("-b")) && arg.size() > 2) {
            mode = arg[1];
            list_spec = arg.substr(2);
        } else if (arg.starts_with("-") && arg.size() > 1) {
            std::fprintf(stderr, "cut: invalid option -- '%.*s'\n", static_cast<int>(arg.size()), arg.data());
            return 1;
        } else {
            files.emplace_back(arg);
        }
    }

    if (mode == 0 || list_spec.empty()) {
        std::fprintf(stderr, "Usage: cut -f|-c|-b LIST [-d DELIM] [-s] [FILE]...\n");
        return 1;
    }

    auto ranges = parse_ranges(list_spec);
    if (files.empty()) files.emplace_back("-");

    auto process_stream = [&](std::istream& in) {
        std::string line;
        while (std::getline(in, line)) {
            if (mode == 'c' || mode == 'b') {
                for (size_t i = 0; i < line.size(); ++i) {
                    if (in_ranges(i + 1, ranges)) std::putchar(line[i]);
                }
                std::putchar('\n');
            } else {
                if (line.find(delim) == std::string::npos) {
                    if (!only_delim) std::printf("%s\n", line.c_str());
                    continue;
                }
                std::vector<std::string_view> fields;
                size_t start = 0;
                for (;;) {
                    auto pos = line.find(delim, start);
                    if (pos == std::string::npos) {
                        fields.emplace_back(std::string_view(line).substr(start));
                        break;
                    }
                    fields.emplace_back(std::string_view(line).substr(start, pos - start));
                    start = pos + 1;
                }
                bool first_printed = true;
                for (size_t idx = 0; idx < fields.size(); ++idx) {
                    if (in_ranges(idx + 1, ranges)) {
                        if (!first_printed) std::putchar(delim);
                        std::fwrite(fields[idx].data(), 1, fields[idx].size(), stdout);
                        first_printed = false;
                    }
                }
                std::putchar('\n');
            }
        }
    };

    int rc = 0;
    for (const auto& path : files) {
        if (path == "-") {
            process_stream(std::cin);
        } else {
            std::ifstream f(path);
            if (!f) {
                std::fprintf(stderr, "cut: %s: %s\n", path.c_str(), std::strerror(errno));
                rc = 1;
                continue;
            }
            process_stream(f);
        }
    }
    return rc;
}

int cmd_sort(int argc, char** argv) {
    bool reverse = false;
    bool numeric = false;
    bool unique = false;
    bool ignore_case = false;
    std::string out_file;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            out_file = argv[++i];
        } else if (arg.starts_with("-") && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'r') reverse = true;
                else if (arg[j] == 'n') numeric = true;
                else if (arg[j] == 'u') unique = true;
                else if (arg[j] == 'f') ignore_case = true;
                else {
                    std::fprintf(stderr, "sort: invalid option -- '%c'\n", arg[j]);
                    return 2;
                }
            }
        } else {
            files.emplace_back(arg);
        }
    }

    if (files.empty()) files.emplace_back("-");

    std::vector<std::string> lines;
    for (const auto& path : files) {
        if (path == "-") {
            std::string l;
            while (std::getline(std::cin, l)) lines.push_back(std::move(l));
        } else {
            std::ifstream f(path);
            if (!f) {
                std::fprintf(stderr, "sort: cannot read: %s: %s\n", path.c_str(), std::strerror(errno));
                return 2;
            }
            std::string l;
            while (std::getline(f, l)) lines.push_back(std::move(l));
        }
    }

    auto cmp = [&](const std::string& a, const std::string& b) {
        if (numeric) {
            double da = std::strtod(a.c_str(), nullptr);
            double db = std::strtod(b.c_str(), nullptr);
            if (da != db) return reverse ? (da > db) : (da < db);
        }
        if (ignore_case) {
            int r = ::strcasecmp(a.c_str(), b.c_str());
            if (r != 0) return reverse ? (r > 0) : (r < 0);
        }
        return reverse ? (a > b) : (a < b);
    };

    std::sort(lines.begin(), lines.end(), cmp);
    if (unique) {
        auto eq = [&](const std::string& a, const std::string& b) {
            if (numeric) return std::strtod(a.c_str(), nullptr) == std::strtod(b.c_str(), nullptr);
            if (ignore_case) return ::strcasecmp(a.c_str(), b.c_str()) == 0;
            return a == b;
        };
        lines.erase(std::unique(lines.begin(), lines.end(), eq), lines.end());
    }

    FILE* out = stdout;
    if (!out_file.empty()) {
        out = std::fopen(out_file.c_str(), "w");
        if (!out) {
            std::fprintf(stderr, "sort: open failed: %s: %s\n", out_file.c_str(), std::strerror(errno));
            return 2;
        }
    }

    for (const auto& l : lines) {
        std::fprintf(out, "%s\n", l.c_str());
    }
    if (out != stdout) std::fclose(out);
    return 0;
}

int cmd_uniq(int argc, char** argv) {
    bool count = false;
    bool only_dup = false;
    bool only_unique = false;
    bool ignore_case = false;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg.starts_with("-") && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'c') count = true;
                else if (arg[j] == 'd') only_dup = true;
                else if (arg[j] == 'u') only_unique = true;
                else if (arg[j] == 'i') ignore_case = true;
                else {
                    std::fprintf(stderr, "uniq: invalid option -- '%c'\n", arg[j]);
                    return 1;
                }
            }
        } else {
            files.emplace_back(arg);
        }
    }

    std::ifstream fin;
    std::istream* in = &std::cin;
    if (!files.empty() && files[0] != "-") {
        fin.open(files[0]);
        if (!fin) {
            std::fprintf(stderr, "uniq: %s: %s\n", files[0].c_str(), std::strerror(errno));
            return 1;
        }
        in = &fin;
    }

    FILE* out = stdout;
    if (files.size() >= 2 && files[1] != "-") {
        out = std::fopen(files[1].c_str(), "w");
        if (!out) {
            std::fprintf(stderr, "uniq: %s: %s\n", files[1].c_str(), std::strerror(errno));
            return 1;
        }
    }

    auto same_line = [&](const std::string& a, const std::string& b) {
        return ignore_case ? (::strcasecmp(a.c_str(), b.c_str()) == 0) : (a == b);
    };

    std::string prev, cur;
    size_t run = 0;
    auto flush_run = [&]() {
        if (run == 0) return;
        if (only_dup && run < 2) return;
        if (only_unique && run > 1) return;
        if (count) std::fprintf(out, "%7zu %s\n", run, prev.c_str());
        else       std::fprintf(out, "%s\n", prev.c_str());
    };

    while (std::getline(*in, cur)) {
        if (run == 0) {
            prev = std::move(cur);
            run = 1;
        } else if (same_line(prev, cur)) {
            ++run;
        } else {
            flush_run();
            prev = std::move(cur);
            run = 1;
        }
    }
    flush_run();

    if (out != stdout) std::fclose(out);
    return 0;
}