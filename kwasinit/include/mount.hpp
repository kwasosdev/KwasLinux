#pragma once

#include <string_view>

namespace kwas {

/// Создаёт target (mkdir 0755) и монтирует. Ошибки логирует, не бросает.
void mount_fs(std::string_view src, std::string_view tgt,
              std::string_view fstype, unsigned long flags = 0,
              const char* data = nullptr);

} // namespace kwas