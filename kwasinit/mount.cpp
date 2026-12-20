#include "mount.hpp"
#include "log.hpp"

#include <cerrno>
#include <string>
#include <sys/mount.h>
#include <sys/stat.h>

namespace kwas {

void mount_fs(std::string_view src, std::string_view tgt,
              std::string_view fstype, unsigned long flags, const char* data) {
    std::string s{src}, t{tgt}, f{fstype};
    ::mkdir(t.c_str(), 0755);
    if (::mount(s.c_str(), t.c_str(), f.c_str(), flags, data) < 0 && errno != EBUSY) {
        log_fail("Failed to mount " + t, errno);
    } else {
        log_ok("Mounted " + t + " (" + f + ")");
    }
}

} // namespace kwas