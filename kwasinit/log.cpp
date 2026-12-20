#include "log.hpp"

#include <cstdio>
#include <cstring>

namespace kwas {

void log_ok(std::string_view msg) noexcept {
    std::fprintf(stderr, " \033[1;32mDone  \033[0m - %.*s\n",
                 static_cast<int>(msg.size()), msg.data());
}

void log_fail(std::string_view msg, int err) noexcept {
    if (err != 0) {
        std::fprintf(stderr, " \033[1;31mFAILED\033[0m - %.*s: %s\n",
                     static_cast<int>(msg.size()), msg.data(), std::strerror(err));
    } else {
        std::fprintf(stderr, " \033[1;31mFAILED\033[0m - %.*s\n",
                     static_cast<int>(msg.size()), msg.data());
    }
}

void log_info(std::string_view msg) noexcept {
    std::fprintf(stderr, "          %.*s\n",
                 static_cast<int>(msg.size()), msg.data());
}

} // namespace kwas