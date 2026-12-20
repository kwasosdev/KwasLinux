#include "net.hpp"
#include "log.hpp"
#include "process.hpp"

#include <filesystem>
#include <string>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>

namespace fs = std::filesystem;

namespace kwas {
namespace {

void spawn_daemon(const std::vector<std::string>& args) {
    if (args.empty()) return;
    pid_t pid = ::fork();
    if (pid != 0) return;

    ::setsid();
    int null_fd = ::open("/dev/null", O_RDWR);
    if (null_fd >= 0) {
        ::dup2(null_fd, 0);
        ::dup2(null_fd, 1);
        ::dup2(null_fd, 2);
        if (null_fd > 2) ::close(null_fd);
    }

    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (const auto& a : args) {
        argv.push_back(const_cast<char*>(a.c_str()));
    }
    argv.push_back(nullptr);

    ::execv(argv[0], argv.data());
    ::_exit(127);
}

int run_cmd_sync(const std::vector<std::string>& args) {
    if (args.empty()) return -1;
    pid_t pid = ::fork();
    if (pid < 0) return -1;

    if (pid == 0) {
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& a : args) {
            argv.push_back(const_cast<char*>(a.c_str()));
        }
        argv.push_back(nullptr);
        ::execv(argv[0], argv.data());
        ::_exit(127);
    }

    int st = 0;
    ::waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

} // namespace

void init_network() {
    run_cmd_sync({"/usr/bin/ip", "link", "set", "lo", "up"});
    run_cmd_sync({"/usr/bin/ip", "addr", "add", "127.0.0.1/8", "dev", "lo"});
    log_ok("Configured loopback interface (lo)");

    std::error_code ec;
    const fs::path net_dir = "/sys/class/net";
    if (!fs::exists(net_dir, ec)) return;

    std::vector<std::string> ifaces;
    for (const auto& entry : fs::directory_iterator(net_dir, ec)) {
        std::string name = entry.path().filename().string();
        if (name == "lo" || !fs::exists(entry.path() / "device", ec)) continue;
        ifaces.push_back(std::move(name));
    }

    if (ifaces.empty()) {
        log_info("No physical network interfaces detected");
        return;
    }

    for (const auto& iface : ifaces) {
        log_info("Starting DHCP client on " + iface + "...");
        spawn_daemon({"/usr/bin/dhcp", "-q", iface});
    }
}

} // namespace kwas
