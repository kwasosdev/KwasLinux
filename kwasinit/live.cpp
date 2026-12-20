#include "live.hpp"
#include "log.hpp"
#include "mount.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <fcntl.h>
#include <unistd.h>
#include <linux/loop.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>

namespace fs = std::filesystem;

namespace kwas {
namespace {

void recursive_delete_ramfs(const fs::path& dir, dev_t root_dev) {
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        const auto& p = entry.path();
        if (p == "/proc" || p == "/sys" || p == "/dev" || p == "/mnt") continue;
        struct stat st{};
        if (::lstat(p.c_str(), &st) == 0 && st.st_dev == root_dev) {
            if (S_ISDIR(st.st_mode)) {
                recursive_delete_ramfs(p, root_dev);
                ::rmdir(p.c_str());
            } else {
                ::unlink(p.c_str());
            }
        }
    }
}

bool is_virtual_block(std::string_view name) noexcept {
    return name.starts_with("loop") ||
           name.starts_with("ram")  ||
           name.starts_with("zram") ||
           name.starts_with("dm-");
}

std::vector<std::string> collect_block_candidates() {
    std::vector<std::string> list = {
        "/dev/sr0", "/dev/vda", "/dev/vda1", "/dev/vdb",
        "/dev/sda", "/dev/sda1", "/dev/sda2", "/dev/sdb", "/dev/sdb1",
        "/dev/nvme0n1p1", "/dev/nvme0n1p2"
    };

    std::error_code ec;
    std::vector<std::string> dynamic_devs;
    for (const auto& entry : fs::directory_iterator("/sys/class/block", ec)) {
        std::string name = entry.path().filename().string();
        if (is_virtual_block(name)) continue;
        std::string dev_path = "/dev/" + name;
        if (std::find(list.begin(), list.end(), dev_path) == list.end()) {
            dynamic_devs.push_back(std::move(dev_path));
        }
    }
    std::sort(dynamic_devs.begin(), dynamic_devs.end());
    list.insert(list.end(), dynamic_devs.begin(), dynamic_devs.end());
    return list;
}

std::string attach_loop_device(const std::string& image_path) {
    int file_fd = ::open(image_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file_fd < 0) {
        log_fail("Failed to open " + image_path, errno);
        return {};
    }

    int ctl_fd = ::open("/dev/loop-control", O_RDWR | O_CLOEXEC);
    if (ctl_fd < 0) {
        log_fail("Failed to open /dev/loop-control", errno);
        ::close(file_fd);
        return {};
    }

    int dev_num = ::ioctl(ctl_fd, LOOP_CTL_GET_FREE);
    ::close(ctl_fd);
    if (dev_num < 0) {
        log_fail("LOOP_CTL_GET_FREE failed", errno);
        ::close(file_fd);
        return {};
    }

    std::string loop_dev = "/dev/loop" + std::to_string(dev_num);
    int loop_fd = ::open(loop_dev.c_str(), O_RDWR | O_CLOEXEC);
    if (loop_fd < 0) {
        loop_fd = ::open(loop_dev.c_str(), O_RDONLY | O_CLOEXEC);
    }
    if (loop_fd < 0) {
        log_fail("Failed to open " + loop_dev, errno);
        ::close(file_fd);
        return {};
    }

    if (::ioctl(loop_fd, LOOP_SET_FD, file_fd) < 0) {
        log_fail("LOOP_SET_FD failed on " + loop_dev, errno);
        ::close(loop_fd);
        ::close(file_fd);
        return {};
    }

    // Без LO_FLAGS_AUTOCLEAR, иначе close(loop_fd) отвяжет устройство до mount()
    loop_info64 info{};
    info.lo_flags = LO_FLAGS_READ_ONLY;
    std::strncpy(reinterpret_cast<char*>(info.lo_file_name), image_path.c_str(), LO_NAME_SIZE - 1);
    ::ioctl(loop_fd, LOOP_SET_STATUS64, &info);

    ::close(loop_fd);
    ::close(file_fd);
    return loop_dev;
}

} // namespace

void boot_live_overlay() {
    log_info("Booting KwasLinux Live media (SquashFS + OverlayFS)...");

    mount_fs("proc",     "/proc", "proc");
    mount_fs("sysfs",    "/sys",  "sysfs");
    mount_fs("devtmpfs", "/dev",  "devtmpfs");

    ::mkdir("/mnt", 0755);
    ::mkdir("/mnt/media", 0755);
    ::mkdir("/mnt/ro", 0755);
    ::mkdir("/mnt/rw", 0755);
    ::mkdir("/mnt/newroot", 0755);

    const std::vector<std::string> fstypes = {"iso9660", "vfat", "ext4"};

    bool found_media = false;
    bool mounted_ro  = false;

    for (int attempt = 0; attempt < 100 && !found_media; ++attempt) {
        const auto candidates = collect_block_candidates();
        for (const auto& dev : candidates) {
            if (!fs::exists(dev)) continue;

            if (::mount(dev.c_str(), "/mnt/ro", "squashfs", MS_RDONLY, nullptr) == 0) {
                log_ok("Mounted SquashFS directly from " + dev);
                found_media = true;
                mounted_ro  = true;
                break;
            }

            for (const auto& fstype : fstypes) {
                if (::mount(dev.c_str(), "/mnt/media", fstype.c_str(), MS_RDONLY, nullptr) == 0) {
                    if (fs::exists("/mnt/media/rootfs.sfs")) {
                        log_ok("Found rootfs.sfs on " + dev + " (" + fstype + ")");
                        found_media = true;
                        break;
                    }
                    ::umount("/mnt/media");
                }
            }
            if (found_media) break;
        }
        if (!found_media) ::usleep(200'000);
    }

    if (!found_media) {
        log_fail("Could not find live media containing rootfs.sfs");
        for (;;) ::pause();
    }

    if (!mounted_ro) {
        std::string loop_dev = attach_loop_device("/mnt/media/rootfs.sfs");
        if (loop_dev.empty()) {
            for (;;) ::pause();
        }
        if (::mount(loop_dev.c_str(), "/mnt/ro", "squashfs", MS_RDONLY, nullptr) < 0) {
            log_fail("Failed to mount " + loop_dev, errno);
            for (;;) ::pause();
        }
        log_ok("Mounted SquashFS image via " + loop_dev + " (/mnt/ro)");
    }

    mount_fs("tmpfs", "/mnt/rw", "tmpfs");
    ::mkdir("/mnt/rw/upper", 0755);
    ::mkdir("/mnt/rw/work", 0755);

    if (::mount("overlay", "/mnt/newroot", "overlay", 0,
                "lowerdir=/mnt/ro,upperdir=/mnt/rw/upper,workdir=/mnt/rw/work") < 0) {
        log_fail("Failed to mount OverlayFS", errno);
        for (;;) ::pause();
    }
    log_ok("Mounted OverlayFS root (/mnt/newroot)");

    ::mkdir("/mnt/newroot/proc", 0755);
    ::mkdir("/mnt/newroot/sys", 0755);
    ::mkdir("/mnt/newroot/dev", 0755);
    ::mkdir("/mnt/newroot/mnt", 0755);
    ::mkdir("/mnt/newroot/mnt/media", 0755);

    ::mount("/proc",      "/mnt/newroot/proc",      nullptr, MS_MOVE, nullptr);
    ::mount("/sys",       "/mnt/newroot/sys",       nullptr, MS_MOVE, nullptr);
    ::mount("/dev",       "/mnt/newroot/dev",       nullptr, MS_MOVE, nullptr);
    ::mount("/mnt/media", "/mnt/newroot/mnt/media", nullptr, MS_MOVE, nullptr);

    struct stat root_st{};
    ::stat("/", &root_st);

    if (::chdir("/mnt/newroot") == 0) {
        recursive_delete_ramfs("/", root_st.st_dev);
        ::mount(".", "/", nullptr, MS_MOVE, nullptr);
        ::chroot(".");
        ::chdir("/");
    }

    log_ok("Switched root to Live OverlayFS, starting main init...");
    ::execl("/usr/sbin/init", "/usr/sbin/init", nullptr);
    log_fail("Failed to exec /usr/sbin/init after switch_root", errno);
    for (;;) ::pause();
}

} // namespace kwas
