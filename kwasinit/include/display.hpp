#pragma once

namespace kwas {

/// Инициализирует дисплей (читает EDID, применяет разрешение и масштабирует шрифт).
void init_display(bool silent = false);

/// Создаёт неблокирующий сокет NETLINK_KOBJECT_UEVENT для отслеживания смены размера окна QEMU / hotplug мониторов.
int open_drm_uevent_socket();

/// Обрабатывает события из сокета uevent и при изменении DRM-коннектора перенастраивает экран.
void handle_drm_uevent(int nl_fd);

} // namespace kwas
