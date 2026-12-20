#include "kmod.hpp"
#include "log.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <unistd.h>
#include <sys/utsname.h>
#include <sys/wait.h>

namespace fs = std::filesystem;

namespace kwas {
namespace {

enum class GpuVendor {
    Nvidia,
    Amd,
    Intel,
    Qemu,
    Other
};

struct GpuDevice {
    GpuVendor vendor;
    std::string pci_slot;
    std::string modalias;
};

std::string read_trimmed_line(const fs::path& p) {
    std::ifstream f(p);
    if (!f) return {};
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) {
        line.pop_back();
    }
    return line;
}

bool cmdline_has_nomodeset() {
    std::ifstream f("/proc/cmdline");
    if (!f) return false;
    std::string token;
    while (f >> token) {
        if (token == "nomodeset") return true;
    }
    return false;
}

int run_modprobe(const std::vector<std::string>& args) {
    if (args.empty()) return 0;

    pid_t pid = ::fork();
    if (pid < 0) return -1;

    if (pid == 0) {
        std::vector<char*> argv;
        argv.reserve(args.size() + 2);
        std::string prog = "/usr/bin/modprobe";
        argv.push_back(prog.data());
        for (const auto& a : args) {
            argv.push_back(const_cast<char*>(a.c_str()));
        }
        argv.push_back(nullptr);

        ::execv(argv[0], argv.data());
        ::_exit(127);
    }

    int status = 0;
    if (::waitpid(pid, &status, 0) < 0) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void collect_non_gpu_modaliases(const fs::path& bus_devices_dir,
                                std::unordered_set<std::string>& seen,
                                std::vector<std::string>& out) {
    std::error_code ec;
    if (!fs::exists(bus_devices_dir, ec)) return;

    for (const auto& entry : fs::directory_iterator(bus_devices_dir, ec)) {
        std::string cls = read_trimmed_line(entry.path() / "class");
        // Пропускаем PCI-видеоконтроллеры (0x03xxxx) — их грузим отдельно по вендору
        if (cls.starts_with("0x03")) continue;

        std::string alias = read_trimmed_line(entry.path() / "modalias");
        if (!alias.empty() && seen.insert(alias).second) {
            out.push_back(std::move(alias));
        }
    }
}

std::vector<GpuDevice> detect_gpus() {
    std::vector<GpuDevice> gpus;
    std::error_code ec;
    const fs::path pci_dir = "/sys/bus/pci/devices";
    if (!fs::exists(pci_dir, ec)) return gpus;

    for (const auto& entry : fs::directory_iterator(pci_dir, ec)) {
        std::string cls = read_trimmed_line(entry.path() / "class");
        if (!cls.starts_with("0x03")) continue;

        std::string vendor_str = read_trimmed_line(entry.path() / "vendor");
        std::string modalias   = read_trimmed_line(entry.path() / "modalias");
        std::string slot       = entry.path().filename().string();

        GpuVendor vendor = GpuVendor::Other;
        if (vendor_str == "0x10de") {
            vendor = GpuVendor::Nvidia;
        } else if (vendor_str == "0x1002") {
            vendor = GpuVendor::Amd;
        } else if (vendor_str == "0x8086") {
            vendor = GpuVendor::Intel;
        } else if (vendor_str == "0x1234" || vendor_str == "0x1af4" || vendor_str == "0x1b36") {
            vendor = GpuVendor::Qemu;
        }

        gpus.push_back({vendor, std::move(slot), std::move(modalias)});
    }
    return gpus;
}

void init_gpu_drivers(const fs::path& mod_dir, const std::vector<GpuDevice>& gpus) {
    if (gpus.empty()) return;

    if (cmdline_has_nomodeset()) {
        log_info("nomodeset active, skipping GPU KMS drivers");
        return;
    }

    std::error_code ec;
    bool loaded_nvidia = false;

    for (const auto& gpu : gpus) {
        switch (gpu.vendor) {
            case GpuVendor::Nvidia:
                if (!loaded_nvidia) {
                    if (fs::exists(mod_dir / "extra" / "nvidia.ko", ec)) {
                        log_info("GPU [" + gpu.pci_slot + "]: NVIDIA detected -> loading proprietary driver");
                        run_modprobe({"-q", "nvidia"});
                        run_modprobe({"-q", "nvidia-modeset"});
                        // fbdev=1 включает нативный KMS-фреймбуфер высокого разрешения на NVIDIA 580+
                        run_modprobe({"-q", "nvidia-drm", "modeset=1", "fbdev=1"});
                        run_modprobe({"-q", "nvidia-uvm"});
                    } else if (!gpu.modalias.empty()) {
                        log_info("GPU [" + gpu.pci_slot + "]: NVIDIA detected -> probing fallback driver");
                        run_modprobe({"-q", gpu.modalias});
                    }
                    loaded_nvidia = true;
                }
                break;

            case GpuVendor::Amd:
                log_info("GPU [" + gpu.pci_slot + "]: AMD detected -> loading amdgpu/radeon");
                if (!gpu.modalias.empty()) {
                    run_modprobe({"-q", gpu.modalias});
                } else {
                    run_modprobe({"-q", "amdgpu"});
                }
                break;

            case GpuVendor::Intel:
                log_info("GPU [" + gpu.pci_slot + "]: Intel detected -> loading i915/xe");
                if (!gpu.modalias.empty()) {
                    run_modprobe({"-q", gpu.modalias});
                } else {
                    run_modprobe({"-q", "i915"});
                }
                break;

            case GpuVendor::Qemu:
                log_info("GPU [" + gpu.pci_slot + "]: QEMU virtual display detected");
                if (!gpu.modalias.empty()) {
                    run_modprobe({"-q", gpu.modalias});
                }
                break;

            case GpuVendor::Other:
                if (!gpu.modalias.empty()) {
                    log_info("GPU [" + gpu.pci_slot + "]: probing generic PCI display driver");
                    run_modprobe({"-q", gpu.modalias});
                }
                break;
        }
    }
}

} // namespace

void load_hardware_modules() {
    utsname uts{};
    if (::uname(&uts) != 0) return;

    fs::path mod_dir = fs::path("/lib/modules") / uts.release;
    std::error_code ec;
    if (!fs::exists(mod_dir / "modules.dep", ec)) {
        log_info("No modules.dep found, skipping kernel module autoload");
        return;
    }

    log_info("Probing hardware modules (PCI / USB)...");

    std::unordered_set<std::string> seen;
    std::vector<std::string> aliases;
    collect_non_gpu_modaliases("/sys/bus/pci/devices", seen, aliases);
    collect_non_gpu_modaliases("/sys/bus/usb/devices", seen, aliases);

    if (!aliases.empty()) {
        std::vector<std::string> cmd = {"-q", "-a"};
        cmd.insert(cmd.end(), aliases.begin(), aliases.end());
        run_modprobe(cmd);
    }

    const auto gpus = detect_gpus();
    init_gpu_drivers(mod_dir, gpus);

    log_ok("Hardware kernel modules loaded");
}

} // namespace kwas
