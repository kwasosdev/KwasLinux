#pragma once

namespace kwas {

/// Сканирует PCI/USB устройства в /sys и подгружает модули ядра (включая GPU и firmware)
/// через /usr/bin/modprobe.
void load_hardware_modules();

} // namespace kwas
