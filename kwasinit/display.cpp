#include "display.hpp"
#include "log.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <fcntl.h>
#include <unistd.h>
#include <linux/fb.h>
#include <linux/netlink.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

namespace fs = std::filesystem;

namespace kwas {
namespace {

struct MonitorInfo {
    std::string connector;
    uint32_t width = 0;
    uint32_t height = 0;
    bool is_nvidia = false;
};

uint32_t last_applied_w = 0;
uint32_t last_applied_h = 0;

std::string read_first_line(const fs::path& p) {
    std::ifstream f(p);
    if (!f) return {};
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) {
        line.pop_back();
    }
    return line;
}

bool parse_mode_str(const std::string& mode, uint32_t& out_w, uint32_t& out_h) {
    unsigned int w = 0, h = 0;
    if (std::sscanf(mode.c_str(), "%ux%u", &w, &h) == 2 && w > 0 && h > 0) {
        out_w = w;
        out_h = h;
        return true;
    }
    return false;
}

MonitorInfo detect_connected_monitor() {
    MonitorInfo info;
    std::error_code ec;
    const fs::path drm_dir = "/sys/class/drm";
    if (!fs::exists(drm_dir, ec)) return info;

    std::vector<fs::path> entries;
    for (const auto& entry : fs::directory_iterator(drm_dir, ec)) {
        entries.push_back(entry.path());
    }
    std::sort(entries.begin(), entries.end());

    for (const auto& dev : entries) {
        std::string name = dev.filename().string();
        if (!name.starts_with("card") || name.find('-') == std::string::npos) continue;

        std::string status = read_first_line(dev / "status");
        if (status != "connected") continue;

        auto dash = name.find('-');
        info.connector = name.substr(dash + 1);

        std::string vendor = read_first_line(dev / "device" / "vendor");
        info.is_nvidia = (vendor == "0x10de");

        std::string best_mode = read_first_line(dev / "modes");
        parse_mode_str(best_mode, info.width, info.height);
        return info;
    }
    return info;
}

} // namespace

void init_display(bool silent) {
    MonitorInfo mon = detect_connected_monitor();

    uint32_t active_w = 0;
    uint32_t active_h = 0;

    int fb_fd = ::open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fb_fd >= 0) {
        fb_var_screeninfo vinfo{};
        if (::ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) == 0) {
            if (!mon.is_nvidia && mon.width > 0 && mon.height > 0 &&
                (vinfo.xres != mon.width || vinfo.yres != mon.height)) {
                vinfo.xres = mon.width;
                vinfo.yres = mon.height;
                vinfo.xres_virtual = mon.width;
                vinfo.yres_virtual = mon.height;
                vinfo.activate = FB_ACTIVATE_NOW;
                ::ioctl(fb_fd, FBIOPUT_VSCREENINFO, &vinfo);
                ::ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo);
            }
            active_w = vinfo.xres;
            active_h = vinfo.yres;
        }
        ::close(fb_fd);
    }

    if (active_w == 0 || active_h == 0) {
        active_w = mon.width;
        active_h = mon.height;
    }

    if (active_w == 0 || active_h == 0) return;

    bool changed = (active_w != last_applied_w || active_h != last_applied_h);
    last_applied_w = active_w;
    last_applied_h = active_h;

    if (!silent && changed) {
        std::string label = mon.connector.empty() ? "fb0" : mon.connector;
        log_ok("Display [" + label + "]: " + std::to_string(active_w) + "x" + std::to_string(active_h));
    }
}

int open_drm_uevent_socket() {
    int fd = ::socket(AF_NETLINK, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
    if (fd < 0) return -1;

    sockaddr_nl addr{};
    addr.nl_family = AF_NETLINK;
    addr.nl_pid = static_cast<uint32_t>(::getpid());
    addr.nl_groups = 1;

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

void handle_drm_uevent(int nl_fd) {
    char buf[4096];
    bool drm_changed = false;

    for (;;) {
        ssize_t len = ::recv(nl_fd, buf, sizeof(buf) - 1, 0);
        if (len <= 0) break;
        buf[len] = '\0';

        std::string_view msg(buf, static_cast<size_t>(len));
        if (msg.find("SUBSYSTEM=drm") != std::string_view::npos &&
            msg.find("HOTPLUG=1") != std::string_view::npos) {
            drm_changed = true;
        }
    }

    if (drm_changed) {
        init_display(true);
    }
}

} // namespace kwas
