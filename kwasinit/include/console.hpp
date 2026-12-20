#pragma once

#include "fd.hpp"

namespace kwas {

/// Возвращает файловый дескриптор активной системной консоли.
/// Ищет по /sys/class/tty/console/active, fallback — tty1/ttyS0/console.
Fd open_console() noexcept;

} // namespace kwas