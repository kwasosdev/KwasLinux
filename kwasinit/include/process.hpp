#pragma once

#include <string>
#include <sys/types.h>
#include <vector>

namespace kwas {

/// PID текущей оболочки (или -1, если её нет).
extern pid_t shell_pid;

/// Перезапускать ли оболочку после её выхода.
extern bool respawn_shell;

/// Fork + setsid + TIOCSCTTY на активной консоли + execvp.
/// В дочернем процессе разблокируются все сигналы (родитель их маскирует).
/// Возвращает PID ребёнка или -1 при ошибке.
pid_t spawn(std::vector<std::string> args) noexcept;

/// Подбирает завершившиеся процессы. Если это был shell_pid и respawn_shell,
/// запускает ksh заново.
void reap_zombies() noexcept;

} // namespace kwas