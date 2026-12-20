#include "kwasutil.hpp"

#include <iostream>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex.h>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct GrepOpts {
    bool extended = false;   // -E
    bool fixed = false;      // -F
    bool ignore_case = false;// -i
    bool invert = false;     // -v
    bool quiet = false;      // -q
    bool line_num = false;   // -n
    bool count_only = false; // -c
    bool files_only = false; // -l
    bool word_match = false; // -w
    bool recursive = false;  // -r / -R
    bool no_filename = false;// -h
    bool with_filename = false;// -H
};

bool is_word_char(unsigned char c) {
    return std::isalnum(c) || c == '_';
}

bool match_fixed(std::string_view line, std::string_view pat, const GrepOpts& opts) {
    if (pat.empty()) return true;

    auto equal_ch = [&](char a, char b) {
        if (!opts.ignore_case) return a == b;
        return std::tolower(static_cast<unsigned char>(a)) ==
               std::tolower(static_cast<unsigned char>(b));
    };

    if (pat.size() > line.size()) return false;
    for (size_t pos = 0; pos + pat.size() <= line.size(); ++pos) {
        bool ok = true;
        for (size_t k = 0; k < pat.size(); ++k) {
            if (!equal_ch(line[pos + k], pat[k])) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        if (opts.word_match) {
            bool left_ok = (pos == 0) || !is_word_char(static_cast<unsigned char>(line[pos - 1]));
            bool right_ok = (pos + pat.size() == line.size()) ||
                            !is_word_char(static_cast<unsigned char>(line[pos + pat.size()]));
            if (!left_ok || !right_ok) continue;
        }
        return true;
    }
    return false;
}

bool match_regex(const std::string& line, const regex_t& re, const GrepOpts& opts) {
    regmatch_t pm{};
    size_t offset = 0;
    while (offset <= line.size()) {
        int flags = (offset > 0) ? REG_NOTBOL : 0;
        if (::regexec(&re, line.c_str() + offset, 1, &pm, flags) != 0) {
            return false;
        }
        if (!opts.word_match) return true;

        size_t start = offset + static_cast<size_t>(pm.rm_so);
        size_t end = offset + static_cast<size_t>(pm.rm_eo);
        bool left_ok = (start == 0) || !is_word_char(static_cast<unsigned char>(line[start - 1]));
        bool right_ok = (end >= line.size()) || !is_word_char(static_cast<unsigned char>(line[end]));
        if (left_ok && right_ok) return true;

        if (pm.rm_eo == 0) ++offset;
        else offset += static_cast<size_t>(pm.rm_eo);
    }
    return false;
}

bool grep_stream(std::istream& in, const std::string& label, bool show_fname,
                 const std::vector<std::string>& patterns, const std::vector<regex_t>& regexes,
                 const GrepOpts& opts, bool& any_matched) {
    std::string line;
    size_t line_no = 0;
    size_t match_count = 0;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ++line_no;

        bool matched = false;
        if (opts.fixed) {
            for (const auto& p : patterns) {
                if (match_fixed(line, p, opts)) {
                    matched = true;
                    break;
                }
            }
        } else {
            for (const auto& re : regexes) {
                if (match_regex(line, re, opts)) {
                    matched = true;
                    break;
                }
            }
        }

        if (opts.invert) matched = !matched;

        if (matched) {
            any_matched = true;
            ++match_count;
            if (opts.quiet) return true;
            if (opts.files_only) {
                std::printf("%s\n", label.c_str());
                return true;
            }
            if (!opts.count_only) {
                if (show_fname) std::printf("%s:", label.c_str());
                if (opts.line_num) std::printf("%zu:", line_no);
                std::printf("%s\n", line.c_str());
            }
        }
    }

    if (opts.count_only && !opts.quiet && !opts.files_only) {
        if (show_fname) std::printf("%s:", label.c_str());
        std::printf("%zu\n", match_count);
    }
    return false;
}

void collect_files(const fs::path& p, bool recursive, std::vector<fs::path>& out, int& err_rc) {
    std::error_code ec;
    if (!fs::exists(p, ec)) {
        std::fprintf(stderr, "grep: %s: No such file or directory\n", p.c_str());
        err_rc = 2;
        return;
    }
    if (fs::is_directory(p, ec)) {
        if (!recursive) {
            std::fprintf(stderr, "grep: %s: Is a directory\n", p.c_str());
            err_rc = 2;
            return;
        }
        for (const auto& entry : fs::recursive_directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
            if (entry.is_regular_file(ec)) {
                out.push_back(entry.path());
            }
        }
    } else {
        out.push_back(p);
    }
}

} // namespace

int cmd_grep(int argc, char** argv) {
    GrepOpts opts;
    std::vector<std::string> patterns;
    std::vector<std::string> inputs;

    // Если вызван как egrep или fgrep по имени бинарника
    std::string_view prog = argv[0];
    if (prog.ends_with("egrep")) opts.extended = true;
    if (prog.ends_with("fgrep")) opts.fixed = true;

    bool end_opts = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (!end_opts && arg == "--") {
            end_opts = true;
            continue;
        }
        if (!end_opts && arg.starts_with('-') && arg.size() > 1) {
            for (size_t j = 1; j < arg.size(); ++j) {
                switch (arg[j]) {
                    case 'E': opts.extended = true; break;
                    case 'F': opts.fixed = true; break;
                    case 'i': opts.ignore_case = true; break;
                    case 'v': opts.invert = true; break;
                    case 'q': opts.quiet = true; break;
                    case 'n': opts.line_num = true; break;
                    case 'c': opts.count_only = true; break;
                    case 'l': opts.files_only = true; break;
                    case 'w': opts.word_match = true; break;
                    case 'r':
                    case 'R': opts.recursive = true; break;
                    case 'h': opts.no_filename = true; break;
                    case 'H': opts.with_filename = true; break;
                    case 'e':
                        if (j + 1 < arg.size()) {
                            patterns.emplace_back(arg.substr(j + 1));
                            j = arg.size();
                        } else if (i + 1 < argc) {
                            patterns.emplace_back(argv[++i]);
                        } else {
                            std::fprintf(stderr, "grep: option requires an argument -- 'e'\n");
                            return 2;
                        }
                        break;
                    default:
                        std::fprintf(stderr, "grep: invalid option -- '%c'\n", arg[j]);
                        return 2;
                }
            }
        } else {
            inputs.emplace_back(arg);
        }
    }

    size_t file_start = 0;
    if (patterns.empty()) {
        if (inputs.empty()) {
            std::fprintf(stderr, "Usage: grep [OPTION]... PATTERNS [FILE]...\n");
            return 2;
        }
        patterns.push_back(std::move(inputs[0]));
        file_start = 1;
    }

    std::vector<regex_t> regexes;
    if (!opts.fixed) {
        int cflags = (opts.extended ? REG_EXTENDED : 0) | (opts.ignore_case ? REG_ICASE : 0);
        regexes.resize(patterns.size());
        for (size_t i = 0; i < patterns.size(); ++i) {
            int err = ::regcomp(&regexes[i], patterns[i].c_str(), cflags);
            if (err != 0) {
                char errbuf[256];
                ::regerror(err, &regexes[i], errbuf, sizeof(errbuf));
                std::fprintf(stderr, "grep: %s\n", errbuf);
                for (size_t k = 0; k < i; ++k) ::regfree(&regexes[k]);
                return 2;
            }
        }
    }

    auto cleanup = [&]() {
        for (auto& re : regexes) ::regfree(&re);
    };

    bool any_matched = false;
    int err_rc = 0;

    if (file_start >= inputs.size()) {
        grep_stream(std::cin, "(standard input)", opts.with_filename, patterns, regexes, opts, any_matched);
        cleanup();
        return any_matched ? 0 : 1;
    }

    std::vector<fs::path> files;
    for (size_t i = file_start; i < inputs.size(); ++i) {
        if (inputs[i] == "-") {
            files.emplace_back("-");
        } else {
            collect_files(inputs[i], opts.recursive, files, err_rc);
        }
    }

    bool show_fname = !opts.no_filename && (opts.with_filename || files.size() > 1 || opts.recursive);

    for (const auto& fpath : files) {
        if (fpath == "-") {
            if (grep_stream(std::cin, "(standard input)", show_fname, patterns, regexes, opts, any_matched) && opts.quiet) {
                break;
            }
            continue;
        }

        std::ifstream f(fpath);
        if (!f) {
            std::fprintf(stderr, "grep: %s: %s\n", fpath.c_str(), std::strerror(errno));
            err_rc = 2;
            continue;
        }
        if (grep_stream(f, fpath.string(), show_fname, patterns, regexes, opts, any_matched) && opts.quiet) {
            break;
        }
    }

    cleanup();
    if (opts.quiet && any_matched) return 0;
    if (err_rc != 0) return err_rc;
    return any_matched ? 0 : 1;
}
