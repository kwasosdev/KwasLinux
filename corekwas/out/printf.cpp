#include "corekwas.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace {

std::string unescape_str(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            out.push_back(s[i]);
            continue;
        }
        char next = s[++i];
        switch (next) {
            case 'a': out.push_back('\a'); break;
            case 'b': out.push_back('\b'); break;
            case 'e': out.push_back('\x1b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'v': out.push_back('\v'); break;
            case '\\': out.push_back('\\'); break;
            case '\'': out.push_back('\''); break;
            case '"': out.push_back('"'); break;
            case 'x': {
                unsigned int val = 0;
                int digits = 0;
                while (digits < 2 && i + 1 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1]))) {
                    char c = s[++i];
                    val = val * 16 + (std::isdigit(c) ? (c - '0') : (std::tolower(c) - 'a' + 10));
                    ++digits;
                }
                if (digits > 0) out.push_back(static_cast<char>(val));
                else out.push_back('x');
                break;
            }
            default:
                if (next >= '0' && next <= '7') {
                    unsigned int val = static_cast<unsigned int>(next - '0');
                    int digits = 1;
                    while (digits < 3 && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '7') {
                        val = val * 8 + static_cast<unsigned int>(s[++i] - '0');
                        ++digits;
                    }
                    out.push_back(static_cast<char>(val));
                } else {
                    out.push_back('\\');
                    out.push_back(next);
                }
                break;
        }
    }
    return out;
}

} // namespace

int cmd_printf(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: printf FORMAT [ARGUMENT]...\n");
        return 1;
    }

    std::string fmt = unescape_str(argv[1]);
    int arg_idx = 2;

    do {
        int start_idx = arg_idx;
        for (size_t i = 0; i < fmt.size(); ++i) {
            if (fmt[i] != '%' || i + 1 >= fmt.size()) {
                std::putchar(fmt[i]);
                continue;
            }
            if (fmt[i + 1] == '%') {
                std::putchar('%');
                ++i;
                continue;
            }

            std::string spec = "%";
            ++i;
            while (i < fmt.size() && std::strchr("-+ #0123456789.", fmt[i])) {
                spec.push_back(fmt[i++]);
            }
            if (i >= fmt.size()) break;

            char conv = fmt[i];
            const char* raw_arg = (arg_idx < argc) ? argv[arg_idx++] : "";

            switch (conv) {
                case 's': {
                    std::printf(spec.append("s").c_str(), raw_arg);
                    break;
                }
                case 'b': {
                    std::string b = unescape_str(raw_arg);
                    spec.back() = '%';
                    std::printf("%s", b.c_str());
                    break;
                }
                case 'c': {
                    std::putchar(raw_arg[0] ? raw_arg[0] : '\0');
                    break;
                }
                case 'd':
                case 'i': {
                    long long v = std::strtoll(raw_arg, nullptr, 0);
                    spec += "lld";
                    std::printf(spec.c_str(), v);
                    break;
                }
                case 'u':
                case 'o':
                case 'x':
                case 'X': {
                    unsigned long long v = std::strtoull(raw_arg, nullptr, 0);
                    spec += "ll";
                    spec.push_back(conv);
                    std::printf(spec.c_str(), v);
                    break;
                }
                case 'f':
                case 'F':
                case 'e':
                case 'E':
                case 'g':
                case 'G': {
                    double v = std::strtod(raw_arg, nullptr);
                    spec.push_back(conv);
                    std::printf(spec.c_str(), v);
                    break;
                }
                default:
                    std::putchar('%');
                    std::putchar(conv);
                    break;
            }
        }
        if (arg_idx == start_idx) break;
    } while (arg_idx < argc);

    return 0;
}
