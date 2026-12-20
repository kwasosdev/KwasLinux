#pragma once

namespace kwas {

enum class ShutdownMode { PowerOff, Reboot, Halt };

/// Завершает все процессы, синхронизирует ФС, размонтирует и вызывает
/// reboot(2). Никогда не возвращается.
[[noreturn]] void do_shutdown(ShutdownMode mode) noexcept;

} // namespace kwas