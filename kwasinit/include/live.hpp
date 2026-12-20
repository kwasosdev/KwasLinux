#pragma once

namespace kwas {

/// Монтирует SquashFS с live-носителя, накладывает OverlayFS и делает
/// switch_root + exec("/usr/sbin/init"). Никогда не возвращается:
/// либо успешный exec, либо бесконечный pause() после ошибки.
[[noreturn]] void boot_live_overlay();

} // namespace kwas