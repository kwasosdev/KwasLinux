#pragma once

#include <string_view>

namespace kwas {

void log_ok(std::string_view msg) noexcept;
void log_fail(std::string_view msg, int err = 0) noexcept;
void log_info(std::string_view msg) noexcept;

} // namespace kwas