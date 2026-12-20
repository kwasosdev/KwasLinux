#include "kwasutil.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <ifaddrs.h>
#include <linux/if_packet.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

struct NlReq {
    nlmsghdr nh;
    ifaddrmsg ifa;
    char buf[256];
};

struct RtReq {
    nlmsghdr nh;
    rtmsg rt;
    char buf[256];
};

void add_rtattr(nlmsghdr* nh, size_t maxlen, int type, const void* data, size_t alen) {
    size_t len = RTA_LENGTH(alen);
    if (NLMSG_ALIGN(nh->nlmsg_len) + RTA_ALIGN(len) > maxlen) return;
    rtattr* rta = reinterpret_cast<rtattr*>(reinterpret_cast<char*>(nh) + NLMSG_ALIGN(nh->nlmsg_len));
    rta->rta_type = static_cast<unsigned short>(type);
    rta->rta_len = static_cast<unsigned short>(len);
    if (alen > 0 && data) {
        std::memcpy(RTA_DATA(rta), data, alen);
    }
    nh->nlmsg_len = static_cast<uint32_t>(NLMSG_ALIGN(nh->nlmsg_len) + RTA_ALIGN(len));
}

int send_netlink(nlmsghdr* nh) {
    int fd = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    if (fd < 0) return -errno;

    sockaddr_nl nladdr{};
    nladdr.nl_family = AF_NETLINK;

    nh->nlmsg_pid = 0;
    nh->nlmsg_seq = 1;
    nh->nlmsg_flags |= NLM_F_REQUEST | NLM_F_ACK;

    if (::sendto(fd, nh, nh->nlmsg_len, 0, reinterpret_cast<sockaddr*>(&nladdr), sizeof(nladdr)) < 0) {
        int err = -errno;
        ::close(fd);
        return err;
    }

    char resp_buf[1024];
    ssize_t len = ::recv(fd, resp_buf, sizeof(resp_buf), 0);
    ::close(fd);
    if (len < static_cast<ssize_t>(sizeof(nlmsghdr))) return -EIO;

    auto* resp = reinterpret_cast<nlmsghdr*>(resp_buf);
    if (resp->nlmsg_type == NLMSG_ERROR) {
        auto* err = reinterpret_cast<nlmsgerr*>(NLMSG_DATA(resp));
        return err->error;
    }
    return 0;
}

int show_interfaces(bool link_only) {
    ifaddrs* ifap = nullptr;
    if (::getifaddrs(&ifap) < 0) {
        std::perror("ip: getifaddrs");
        return 1;
    }

    int ctl_fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    std::vector<std::string> seen;

    for (ifaddrs* ifa = ifap; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_name) continue;
        std::string name = ifa->ifa_name;
        bool already = false;
        for (const auto& s : seen) {
            if (s == name) {
                already = true;
                break;
            }
        }
        if (already) continue;
        seen.push_back(name);

        unsigned int idx = ::if_nametoindex(name.c_str());
        unsigned int flags = ifa->ifa_flags;
        int mtu = 0;
        std::string mac_str;

        if (ctl_fd >= 0) {
            ifreq ifr{};
            std::strncpy(ifr.ifr_name, name.c_str(), IFNAMSIZ - 1);
            if (::ioctl(ctl_fd, SIOCGIFMTU, &ifr) == 0) mtu = ifr.ifr_mtu;
            if (::ioctl(ctl_fd, SIOCGIFHWADDR, &ifr) == 0) {
                auto* hw = reinterpret_cast<unsigned char*>(ifr.ifr_hwaddr.sa_data);
                char mac_buf[32];
                std::snprintf(mac_buf, sizeof(mac_buf), "%02x:%02x:%02x:%02x:%02x:%02x",
                              hw[0], hw[1], hw[2], hw[3], hw[4], hw[5]);
                mac_str = mac_buf;
            }
        }

        std::printf("%u: \033[1;36m%s\033[0m: <%s%s> mtu %d state %s\n",
                    idx, name.c_str(),
                    (flags & IFF_UP) ? "UP" : "DOWN",
                    (flags & IFF_RUNNING) ? ",LOWER_UP" : "",
                    mtu,
                    (flags & IFF_UP) ? "\033[1;32mUP\033[0m" : "\033[1;31mDOWN\033[0m");

        if (!mac_str.empty() && name != "lo") {
            std::printf("    link/ether %s\n", mac_str.c_str());
        } else if (name == "lo") {
            std::printf("    link/loopback 00:00:00:00:00:00\n");
        }

        if (!link_only) {
            for (ifaddrs* cur = ifap; cur != nullptr; cur = cur->ifa_next) {
                if (!cur->ifa_name || !cur->ifa_addr || name != cur->ifa_name) continue;
                if (cur->ifa_addr->sa_family == AF_INET) {
                    auto* sin = reinterpret_cast<sockaddr_in*>(cur->ifa_addr);
                    auto* mask = reinterpret_cast<sockaddr_in*>(cur->ifa_netmask);
                    char ip_buf[INET_ADDRSTRLEN]{};
                    ::inet_ntop(AF_INET, &sin->sin_addr, ip_buf, sizeof(ip_buf));
                    int prefix = mask ? __builtin_popcount(ntohl(mask->sin_addr.s_addr)) : 24;
                    std::printf("    inet \033[1;33m%s/%d\033[0m scope %s %s\n",
                                ip_buf, prefix, (name == "lo") ? "host" : "global", name.c_str());
                }
            }
        }
    }

    if (ctl_fd >= 0) ::close(ctl_fd);
    ::freeifaddrs(ifap);
    return 0;
}

int set_link_state(const std::string& ifname, bool up) {
    int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        std::perror("ip: socket");
        return 1;
    }

    ifreq ifr{};
    std::strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);
    if (::ioctl(fd, SIOCGIFFLAGS, &ifr) < 0) {
        std::fprintf(stderr, "ip: cannot find device '%s': %s\n", ifname.c_str(), std::strerror(errno));
        ::close(fd);
        return 1;
    }

    if (up) ifr.ifr_flags |= IFF_UP;
    else    ifr.ifr_flags &= ~IFF_UP;

    if (::ioctl(fd, SIOCSIFFLAGS, &ifr) < 0) {
        std::fprintf(stderr, "ip: failed to set link state on '%s': %s\n", ifname.c_str(), std::strerror(errno));
        ::close(fd);
        return 1;
    }

    ::close(fd);
    return 0;
}

int modify_addr(const std::string& cidr, const std::string& ifname, bool add) {
    unsigned int idx = ::if_nametoindex(ifname.c_str());
    if (idx == 0) {
        std::fprintf(stderr, "ip: cannot find device '%s'\n", ifname.c_str());
        return 1;
    }

    auto slash = cidr.find('/');
    std::string ip_part = (slash == std::string::npos) ? cidr : cidr.substr(0, slash);
    int prefix = (slash == std::string::npos) ? 24 : std::atoi(cidr.substr(slash + 1).c_str());

    in_addr addr{};
    if (::inet_pton(AF_INET, ip_part.c_str(), &addr) != 1 || prefix < 0 || prefix > 32) {
        std::fprintf(stderr, "ip: invalid IPv4 CIDR '%s'\n", cidr.c_str());
        return 1;
    }

    NlReq req{};
    req.nh.nlmsg_len = NLMSG_LENGTH(sizeof(ifaddrmsg));
    req.nh.nlmsg_type = add ? RTM_NEWADDR : RTM_DELADDR;
    if (add) req.nh.nlmsg_flags = NLM_F_CREATE | NLM_F_REPLACE;

    req.ifa.ifa_family = AF_INET;
    req.ifa.ifa_prefixlen = static_cast<uint8_t>(prefix);
    req.ifa.ifa_scope = (ip_part.starts_with("127.")) ? RT_SCOPE_HOST : RT_SCOPE_UNIVERSE;
    req.ifa.ifa_index = idx;

    add_rtattr(&req.nh, sizeof(req), IFA_LOCAL, &addr, sizeof(addr));
    add_rtattr(&req.nh, sizeof(req), IFA_ADDRESS, &addr, sizeof(addr));

    if (add && prefix < 31) {
        uint32_t mask = (prefix == 0) ? 0 : htonl(0xFFFFFFFFu << (32 - prefix));
        in_addr brd{};
        brd.s_addr = addr.s_addr | ~mask;
        add_rtattr(&req.nh, sizeof(req), IFA_BROADCAST, &brd, sizeof(brd));
    }

    int err = send_netlink(&req.nh);
    if (err < 0) {
        std::fprintf(stderr, "ip: RTM_%sADDR failed: %s\n", add ? "NEW" : "DEL", std::strerror(-err));
        return 1;
    }
    return 0;
}

int show_routes() {
    std::ifstream f("/proc/net/route");
    if (!f) {
        std::perror("ip: /proc/net/route");
        return 1;
    }

    std::string line;
    std::getline(f, line);
    while (std::getline(f, line)) {
        std::istringstream iss(line);
        std::string iface;
        uint32_t dest = 0, gw = 0, flags = 0, refcnt = 0, use = 0, metric = 0, mask = 0;
        if (!(iss >> iface >> std::hex >> dest >> gw >> flags >> refcnt >> use >> metric >> mask)) {
            continue;
        }
        if (!(flags & 0x1)) continue;

        char dst_str[INET_ADDRSTRLEN]{};
        char gw_str[INET_ADDRSTRLEN]{};
        in_addr d_addr{dest}, g_addr{gw};
        ::inet_ntop(AF_INET, &d_addr, dst_str, sizeof(dst_str));
        ::inet_ntop(AF_INET, &g_addr, gw_str, sizeof(gw_str));

        if (dest == 0 && mask == 0) {
            std::printf("default via %s dev %s metric %u\n", gw_str, iface.c_str(), metric);
        } else {
            int prefix = __builtin_popcount(ntohl(mask));
            if (gw != 0) {
                std::printf("%s/%d via %s dev %s metric %u\n", dst_str, prefix, gw_str, iface.c_str(), metric);
            } else {
                std::printf("%s/%d dev %s scope link metric %u\n", dst_str, prefix, iface.c_str(), metric);
            }
        }
    }
    return 0;
}

int add_default_route(const std::string& gw_ip, const std::string& ifname) {
    in_addr gw{};
    if (::inet_pton(AF_INET, gw_ip.c_str(), &gw) != 1) {
        std::fprintf(stderr, "ip: invalid gateway IP '%s'\n", gw_ip.c_str());
        return 1;
    }

    RtReq req{};
    req.nh.nlmsg_len = NLMSG_LENGTH(sizeof(rtmsg));
    req.nh.nlmsg_type = RTM_NEWROUTE;
    req.nh.nlmsg_flags = NLM_F_CREATE | NLM_F_REPLACE;

    req.rt.rtm_family = AF_INET;
    req.rt.rtm_table = RT_TABLE_MAIN;
    req.rt.rtm_protocol = RTPROT_BOOT;
    req.rt.rtm_scope = RT_SCOPE_UNIVERSE;
    req.rt.rtm_type = RTN_UNICAST;

    add_rtattr(&req.nh, sizeof(req), RTA_GATEWAY, &gw, sizeof(gw));
    if (!ifname.empty()) {
        unsigned int idx = ::if_nametoindex(ifname.c_str());
        if (idx == 0) {
            std::fprintf(stderr, "ip: cannot find device '%s'\n", ifname.c_str());
            return 1;
        }
        add_rtattr(&req.nh, sizeof(req), RTA_OIF, &idx, sizeof(idx));
    }

    int err = send_netlink(&req.nh);
    if (err < 0) {
        std::fprintf(stderr, "ip: RTM_NEWROUTE failed: %s\n", std::strerror(-err));
        return 1;
    }
    return 0;
}

} // namespace

int cmd_ip(int argc, char** argv) {
    if (argc < 2) {
        return show_interfaces(false);
    }

    std::string_view obj = argv[1];
    if (obj == "a" || obj == "addr" || obj == "address") {
        if (argc == 2 || std::string_view(argv[2]) == "show") {
            return show_interfaces(false);
        }
        std::string_view action = argv[2];
        if ((action == "add" || action == "del") && argc >= 6 && std::string_view(argv[4]) == "dev") {
            return modify_addr(argv[3], argv[5], action == "add");
        }
    } else if (obj == "l" || obj == "link") {
        if (argc == 2 || std::string_view(argv[2]) == "show") {
            return show_interfaces(true);
        }
        if (std::string_view(argv[2]) == "set" && argc >= 5) {
            std::string_view state = argv[4];
            if (state == "up" || state == "down") {
                return set_link_state(argv[3], state == "up");
            }
        }
    } else if (obj == "r" || obj == "route") {
        if (argc == 2 || std::string_view(argv[2]) == "show") {
            return show_routes();
        }
        if (std::string_view(argv[2]) == "add" && argc >= 6 &&
            std::string_view(argv[3]) == "default" && std::string_view(argv[4]) == "via") {
            std::string ifname;
            if (argc >= 8 && std::string_view(argv[6]) == "dev") {
                ifname = argv[7];
            }
            return add_default_route(argv[5], ifname);
        }
    }

    std::fprintf(stderr,
                 "Usage:\n"
                 "  ip [addr|link|route]\n"
                 "  ip link set <iface> up|down\n"
                 "  ip addr add|del <ip>/<prefix> dev <iface>\n"
                 "  ip route add default via <gateway> [dev <iface>]\n");
    return 1;
}
