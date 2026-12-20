#include "ksh.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fnmatch.h>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace ksh {
namespace {

bool is_var_start(char c) noexcept {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool is_var_char(char c) noexcept {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

std::string lookup_scalar(std::string_view name) {
    if (name == "?") return std::to_string(last_status);
    if (name == "$") return std::to_string(::getpid());
    if (name == "#") return std::to_string(positional_args.size());
    if (name == "0") return script_name;
    if (name == "@" || name == "*") {
        std::string joined;
        for (size_t i = 0; i < positional_args.size(); ++i) {
            if (i > 0) joined.push_back(' ');
            joined += positional_args[i];
        }
        return joined;
    }

    if (!name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isdigit(c); })) {
        size_t idx = static_cast<size_t>(std::strtoull(std::string(name).c_str(), nullptr, 10));
        if (idx >= 1 && idx <= positional_args.size()) {
            return positional_args[idx - 1];
        }
        return {};
    }

    std::string key(name);
    if (const char* v = std::getenv(key.c_str())) {
        return v;
    }
    auto it = shell_arrays.find(key);
    if (it != shell_arrays.end() && !it->second.empty()) {
        return it->second[0];
    }
    return {};
}

bool var_is_set(std::string_view name) {
    if (name == "?" || name == "$" || name == "#" || name == "0" || name == "@" || name == "*") return true;
    if (!name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isdigit(c); })) {
        size_t idx = static_cast<size_t>(std::strtoull(std::string(name).c_str(), nullptr, 10));
        return idx >= 1 && idx <= positional_args.size();
    }
    std::string key(name);
    return std::getenv(key.c_str()) != nullptr || shell_arrays.contains(key);
}

struct ArithParser {
    std::string_view s;
    size_t pos = 0;

    void skip_ws() {
        while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
    }

    long long parse_expr() { return parse_or(); }

    long long parse_or() {
        long long v = parse_and();
        while (true) {
            skip_ws();
            if (s.substr(pos).starts_with("||")) {
                pos += 2;
                long long r = parse_and();
                v = (v != 0 || r != 0) ? 1 : 0;
            } else {
                break;
            }
        }
        return v;
    }

    long long parse_and() {
        long long v = parse_cmp();
        while (true) {
            skip_ws();
            if (s.substr(pos).starts_with("&&")) {
                pos += 2;
                long long r = parse_cmp();
                v = (v != 0 && r != 0) ? 1 : 0;
            } else {
                break;
            }
        }
        return v;
    }

    long long parse_cmp() {
        long long v = parse_add();
        while (true) {
            skip_ws();
            std::string_view rem = s.substr(pos);
            if (rem.starts_with("==")) { pos += 2; v = (v == parse_add()); }
            else if (rem.starts_with("!=")) { pos += 2; v = (v != parse_add()); }
            else if (rem.starts_with("<=")) { pos += 2; v = (v <= parse_add()); }
            else if (rem.starts_with(">=")) { pos += 2; v = (v >= parse_add()); }
            else if (rem.starts_with("<") && !rem.starts_with("<<")) { pos += 1; v = (v < parse_add()); }
            else if (rem.starts_with(">") && !rem.starts_with(">>")) { pos += 1; v = (v > parse_add()); }
            else break;
        }
        return v;
    }

    long long parse_add() {
        long long v = parse_mul();
        while (true) {
            skip_ws();
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
                char op = s[pos++];
                long long r = parse_mul();
                v = (op == '+') ? (v + r) : (v - r);
            } else {
                break;
            }
        }
        return v;
    }

    long long parse_mul() {
        long long v = parse_unary();
        while (true) {
            skip_ws();
            if (pos < s.size() && (s[pos] == '*' || s[pos] == '/' || s[pos] == '%')) {
                char op = s[pos++];
                long long r = parse_unary();
                if (op == '*') v *= r;
                else if (r != 0) v = (op == '/') ? (v / r) : (v % r);
                else v = 0;
            } else {
                break;
            }
        }
        return v;
    }

    long long parse_unary() {
        skip_ws();
        if (pos < s.size()) {
            if (s[pos] == '+') { ++pos; return parse_unary(); }
            if (s[pos] == '-') { ++pos; return -parse_unary(); }
            if (s[pos] == '!') { ++pos; return !parse_unary(); }
            if (s[pos] == '~') { ++pos; return ~parse_unary(); }
        }
        return parse_primary();
    }

    long long parse_primary() {
        skip_ws();
        if (pos < s.size() && s[pos] == '(') {
            ++pos;
            long long v = parse_expr();
            skip_ws();
            if (pos < s.size() && s[pos] == ')') ++pos;
            return v;
        }
        if (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
            size_t start = pos;
            while (pos < s.size() && (std::isalnum(static_cast<unsigned char>(s[pos])) || s[pos] == '_')) ++pos;
            std::string num_str(s.substr(start, pos - start));
            return std::strtoll(num_str.c_str(), nullptr, 0);
        }
        if (pos < s.size() && is_var_start(s[pos])) {
            size_t start = pos;
            while (pos < s.size() && is_var_char(s[pos])) ++pos;
            std::string_view var_name = s.substr(start, pos - start);
            std::string val = lookup_scalar(var_name);
            return val.empty() ? 0 : std::strtoll(val.c_str(), nullptr, 0);
        }
        return 0;
    }
};

std::string expand_braced(std::string_view expr) {
    if (expr.empty()) return {};

    // ${#ARR[@]} или ${#VAR}
    if (expr[0] == '#') {
        std::string_view inner = expr.substr(1);
        if (inner.ends_with("[@]") || inner.ends_with("[*]")) {
            std::string arr_name(inner.substr(0, inner.size() - 3));
            auto it = shell_arrays.find(arr_name);
            return std::to_string(it != shell_arrays.end() ? it->second.size() : 0);
        }
        return std::to_string(lookup_scalar(inner).size());
    }

    // ${ARR[idx]}
    auto lbr = expr.find('[');
    if (lbr != std::string_view::npos && expr.back() == ']') {
        std::string arr_name(expr.substr(0, lbr));
        std::string_view idx_str = expr.substr(lbr + 1, expr.size() - lbr - 2);
        auto it = shell_arrays.find(arr_name);
        if (it == shell_arrays.end()) return {};
        if (idx_str == "@" || idx_str == "*") {
            std::string joined;
            for (size_t i = 0; i < it->second.size(); ++i) {
                if (i > 0) joined.push_back(' ');
                joined += it->second[i];
            }
            return joined;
        }
        size_t idx = static_cast<size_t>(std::strtoull(expand_word(idx_str).c_str(), nullptr, 10));
        return (idx < it->second.size()) ? it->second[idx] : "";
    }

    // Операторы ${VAR:-word}, ${VAR-word}, ${VAR:=word}, ${VAR:+word}
    size_t op_pos = std::string_view::npos;
    for (size_t i = 0; i < expr.size(); ++i) {
        if (expr[i] == ':' || expr[i] == '-' || expr[i] == '=' || expr[i] == '+') {
            op_pos = i;
            break;
        }
    }

    if (op_pos == std::string_view::npos) {
        if (shell_opts.nounset && !var_is_set(expr)) {
            std::fprintf(stderr, "ksh: %.*s: unbound variable\n", static_cast<int>(expr.size()), expr.data());
            last_status = 1;
        }
        return lookup_scalar(expr);
    }

    std::string_view name = expr.substr(0, op_pos);
    bool colon = (expr[op_pos] == ':');
    size_t sign_idx = colon ? op_pos + 1 : op_pos;
    if (sign_idx >= expr.size()) return lookup_scalar(name);

    char op = expr[sign_idx];
    std::string_view word = expr.substr(sign_idx + 1);
    std::string val = lookup_scalar(name);
    bool is_empty = colon ? val.empty() : !var_is_set(name);

    if (op == '-') {
        return is_empty ? expand_word(word) : val;
    }
    if (op == '=') {
        if (is_empty) {
            std::string expanded = expand_word(word);
            ::setenv(std::string(name).c_str(), expanded.c_str(), 1);
            return expanded;
        }
        return val;
    }
    if (op == '+') {
        return is_empty ? "" : expand_word(word);
    }
    return val;
}

size_t find_matching_paren(std::string_view s, size_t start_after_open) {
    int depth = 1;
    bool in_sq = false;
    bool in_dq = false;
    for (size_t i = start_after_open; i < s.size(); ++i) {
        char c = s[i];
        if (c == '\\' && !in_sq && i + 1 < s.size()) {
            ++i;
            continue;
        }
        if (c == '\'' && !in_dq) { in_sq = !in_sq; continue; }
        if (c == '"' && !in_sq)  { in_dq = !in_dq; continue; }
        if (in_sq || in_dq) continue;

        if (c == '(') ++depth;
        else if (c == ')') {
            --depth;
            if (depth == 0) return i;
        }
    }
    return std::string_view::npos;
}

size_t find_matching_brace(std::string_view s, size_t start_after_open) {
    int depth = 1;
    for (size_t i = start_after_open; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            continue;
        }
        if (s[i] == '{') ++depth;
        else if (s[i] == '}') {
            --depth;
            if (depth == 0) return i;
        }
    }
    return std::string_view::npos;
}

bool has_glob_chars(std::string_view s) {
    return s.find_first_of("*?") != std::string_view::npos;
}

std::vector<std::string> expand_glob(const std::string& pattern) {
    if (!has_glob_chars(pattern)) return {pattern};

    fs::path p(pattern);
    fs::path dir = p.has_parent_path() ? p.parent_path() : fs::path(".");
    std::string mask = p.filename().string();
    if (!has_glob_chars(mask)) return {pattern};

    std::error_code ec;
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return {pattern};

    std::vector<std::string> matches;
    bool match_dot = mask.starts_with('.');

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        std::string fname = entry.path().filename().string();
        if (!match_dot && fname.starts_with('.')) continue;
        if (::fnmatch(mask.c_str(), fname.c_str(), 0) == 0) {
            if (p.has_parent_path()) {
                matches.push_back((dir / fname).string());
            } else {
                matches.push_back(fname);
            }
        }
    }

    if (matches.empty()) return {pattern};
    std::sort(matches.begin(), matches.end());
    return matches;
}

} // namespace

std::string expand_word(std::string_view word, bool is_single_quoted) {
    if (is_single_quoted) return std::string(word);

    std::string out;
    out.reserve(word.size());

    bool in_sq = false;
    bool in_dq = false;

    for (size_t i = 0; i < word.size(); ++i) {
        char c = word[i];

        if (c == '\\' && !in_sq && i + 1 < word.size()) {
            char next = word[i + 1];
            if (!in_dq || next == '$' || next == '`' || next == '"' || next == '\\' || next == '\n') {
                ++i;
                if (next != '\n') out.push_back(next);
                continue;
            }
        }

        if (c == '\'' && !in_dq) {
            in_sq = !in_sq;
            continue;
        }
        if (c == '"' && !in_sq) {
            in_dq = !in_dq;
            continue;
        }

        if (in_sq) {
            out.push_back(c);
            continue;
        }

        // Раскрытие тильды ~ в начале слова или после :
        if (c == '~' && !in_dq && (i == 0 || word[i - 1] == ':' || word[i - 1] == '=')) {
            if (i + 1 == word.size() || word[i + 1] == '/' || word[i + 1] == ':') {
                const char* home = std::getenv("HOME");
                out += home ? home : "/root";
                continue;
            }
        }

        // Обратные кавычки `cmd`
        if (c == '`') {
            auto end_bt = word.find('`', i + 1);
            if (end_bt != std::string_view::npos) {
                std::string_view sub = word.substr(i + 1, end_bt - (i + 1));
                out += capture_command_output(sub);
                i = end_bt;
                continue;
            }
        }

        if (c == '$' && i + 1 < word.size()) {
            char next = word[i + 1];

            // Подстановка команды $(...) и арифметики $((...))
            if (next == '(') {
                if (i + 2 < word.size() && word[i + 2] == '(') {
                    auto end_p = find_matching_paren(word, i + 3);
                    if (end_p != std::string_view::npos && end_p + 1 < word.size() && word[end_p + 1] == ')') {
                        std::string expr = expand_word(word.substr(i + 3, end_p - (i + 3)));
                        ArithParser ap{expr};
                        out += std::to_string(ap.parse_expr());
                        i = end_p + 1;
                        continue;
                    }
                }

                auto end_p = find_matching_paren(word, i + 2);
                if (end_p != std::string_view::npos) {
                    std::string_view sub = word.substr(i + 2, end_p - (i + 2));
                    out += capture_command_output(sub);
                    i = end_p;
                    continue;
                }
            }

            // Фигурные скобки ${...}
            if (next == '{') {
                auto end_b = find_matching_brace(word, i + 2);
                if (end_b != std::string_view::npos) {
                    out += expand_braced(word.substr(i + 2, end_b - (i + 2)));
                    i = end_b;
                    continue;
                }
            }

            // Спецпеременные $?, $$, $#, $@, $*, $0..$9
            if (next == '?' || next == '$' || next == '#' || next == '@' || next == '*' ||
                std::isdigit(static_cast<unsigned char>(next))) {
                out += lookup_scalar(word.substr(i + 1, 1));
                ++i;
                continue;
            }

            // Обычная переменная $VAR
            if (is_var_start(next)) {
                size_t end_v = i + 2;
                while (end_v < word.size() && is_var_char(word[end_v])) {
                    ++end_v;
                }
                std::string_view vname = word.substr(i + 1, end_v - (i + 1));
                if (shell_opts.nounset && !var_is_set(vname)) {
                    std::fprintf(stderr, "ksh: %.*s: unbound variable\n", static_cast<int>(vname.size()), vname.data());
                    last_status = 1;
                }
                out += lookup_scalar(vname);
                i = end_v - 1;
                continue;
            }
        }

        out.push_back(c);
    }

    return out;
}

std::vector<std::string> expand_word_list(std::string_view word) {
    if (word == "\"$@\"" || word == "$@") {
        return positional_args;
    }
    if ((word.starts_with("\"${") && word.ends_with("[@]}\"")) ||
        (word.starts_with("${") && word.ends_with("[@]}"))) {
        size_t start = word.starts_with('"') ? 3 : 2;
        size_t trim = word.starts_with('"') ? 5 : 4;
        std::string arr_name(word.substr(start, word.size() - trim));
        auto it = shell_arrays.find(arr_name);
        if (it != shell_arrays.end()) return it->second;
        return {};
    }

    bool quoted = (word.find('\'') != std::string_view::npos || word.find('"') != std::string_view::npos);
    std::string expanded = expand_word(word, false);
    if (quoted) {
        return {expanded};
    }
    return expand_glob(expanded);
}

std::vector<std::string> tokenize(std::string_view line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool in_sq = false;
    bool in_dq = false;
    bool has_token = false;

    auto flush = [&]() {
        if (has_token) {
            tokens.push_back(std::move(cur));
            cur.clear();
            has_token = false;
        }
    };

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (c == '\\' && !in_sq && i + 1 < line.size()) {
            cur.push_back(c);
            cur.push_back(line[++i]);
            has_token = true;
            continue;
        }

        if (c == '\'' && !in_dq) {
            in_sq = !in_sq;
            cur.push_back(c);
            has_token = true;
            continue;
        }
        if (c == '"' && !in_sq) {
            in_dq = !in_dq;
            cur.push_back(c);
            has_token = true;
            continue;
        }

        if (in_sq || in_dq) {
            cur.push_back(c);
            has_token = true;
            continue;
        }

        if (c == '$' && i + 1 < line.size() && line[i + 1] == '(') {
            auto end_p = find_matching_paren(line, i + 2);
            if (end_p != std::string_view::npos) {
                cur.append(line.substr(i, end_p - i + 1));
                has_token = true;
                i = end_p;
                continue;
            }
        }

        if (c == '#' && !has_token) {
            break;
        }

        if (std::isspace(static_cast<unsigned char>(c))) {
            flush();
            continue;
        }

        if (i + 2 < line.size()) {
            std::string_view three = line.substr(i, 3);
            if (three == "1>>" || three == "2>>") {
                flush();
                tokens.emplace_back(three);
                i += 2;
                continue;
            }
        }

        if (i + 1 < line.size()) {
            std::string_view two = line.substr(i, 2);
            if (two == "&&" || two == "||" || two == ";;" || two == ">>" ||
                two == "<<" || two == "&>" || two == "2>" || two == "1>") {
                if (two == "2>" && i + 3 < line.size() && line.substr(i, 4) == "2>&1") {
                    flush();
                    tokens.emplace_back("2>&1");
                    i += 3;
                    continue;
                }
                if (two == "1>" && i + 3 < line.size() && line.substr(i, 4) == "1>&2") {
                    flush();
                    tokens.emplace_back("1>&2");
                    i += 3;
                    continue;
                }
                flush();
                tokens.emplace_back(two);
                ++i;
                continue;
            }
        }

        if (c == '|' || c == '<' || c == '>' || c == ';' || c == '&' || c == '(' || c == ')') {
            flush();
            tokens.emplace_back(1, c);
            continue;
        }

        cur.push_back(c);
        has_token = true;
    }

    flush();
    return tokens;
}

std::vector<Command> parse_pipeline(const std::vector<std::string>& tokens) {
    std::vector<Command> pipeline;
    Command current;

    for (size_t i = 0; i < tokens.size(); ++i) {
        const auto& tok = tokens[i];
        if (tok == "|") {
            pipeline.push_back(std::move(current));
            current = Command{};
        } else if (tok == "<" && i + 1 < tokens.size()) {
            current.redirs.push_back({0, expand_word(tokens[++i]), false, false, {}});
        } else if ((tok == ">" || tok == "1>") && i + 1 < tokens.size()) {
            current.redirs.push_back({1, expand_word(tokens[++i]), false, false, {}});
        } else if ((tok == ">>" || tok == "1>>") && i + 1 < tokens.size()) {
            current.redirs.push_back({1, expand_word(tokens[++i]), true, false, {}});
        } else if (tok == "2>" && i + 1 < tokens.size()) {
            current.redirs.push_back({2, expand_word(tokens[++i]), false, false, {}});
        } else if (tok == "2>>" && i + 1 < tokens.size()) {
            current.redirs.push_back({2, expand_word(tokens[++i]), true, false, {}});
        } else if (tok == "&>" && i + 1 < tokens.size()) {
            current.redirs.push_back({-1, expand_word(tokens[++i]), false, false, {}});
        } else if (tok == "2>&1") {
            current.redirs.push_back({2, "&1", false, false, {}});
        } else if (tok == "1>&2") {
            current.redirs.push_back({1, "&2", false, false, {}});
        } else {
            if (current.args.empty() && tok.find('=') != std::string::npos &&
                !tok.starts_with('-') && !tok.starts_with('[')) {
                auto eq = tok.find('=');
                std::string_view lhs = std::string_view(tok).substr(0, eq);
                if (!lhs.empty() && is_var_start(lhs[0]) &&
                    std::all_of(lhs.begin(), lhs.end(), is_var_char)) {
                    current.assignments.push_back(tok);
                    continue;
                }
            }
            auto expanded = expand_word_list(tok);
            current.args.insert(current.args.end(), expanded.begin(), expanded.end());
        }
    }

    if (!current.args.empty() || !current.assignments.empty() || !current.redirs.empty()) {
        pipeline.push_back(std::move(current));
    }
    return pipeline;
}

} // namespace ksh
