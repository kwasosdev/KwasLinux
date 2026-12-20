#pragma once

namespace kwas {

/// Создаёт базовые /etc/hosts и /etc/resolv.conf, поднимает интерфейс lo (127.0.0.1/8)
/// и запускает DHCP-клиент в фоне на обнаруженных физических сетевых интерфейсах.
void init_network();

} // namespace kwas
