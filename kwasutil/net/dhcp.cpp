#include "kwasutil.hpp"

#include <arpa/inet.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <poll.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr uint32_t DHCP_MAGIC_COOKIE = 0x63825363;
constexpr uint16_t DHCP_CLIENT_PORT  = 68;
constexpr uint16_t DHCP_SERVER_PORT  = 67;

enum DhcpMsgType : uint8_t {
    DHCPDISCOVER = 1,
    DHCPOFFER    = 2,
    DHCPREQUEST  = 3,
    DHCPACK      = 5
};

#pragma pack(push, 1)
struct DhcpPacket {
    uint8_t  op;
    uint8_t  htype;
    uint8_t  hlen;
    uint8_t  hops;
    uint32_t xid;
    uint16_t secs;
    uint16_t flags;
    uint32_t ciaddr;
    uint32_t yiaddr;
    uint32_t siaddr;
    uint32_t giaddr;
    uint8_t  chaddr[16];
    uint8_t  sname[64];
    uint8_t  file[128];
    uint32_t magic;
    uint8_t  options[312];
};
#pragma pack(pop)

struct DhcpLease {
    uint32_t yiaddr = 0;
    uint32_t subnet_mask = 0;
    uint32_t router = 0;
    uint32_t server_id = 0;
    std::vector<uint32_t> dns_servers;
    uint8_t msg_type = 0;
};

uint16_t ip_checksum(const void* data, size_t len) {
    const auto* ptr = static_cast<const uint16_t*>(data);
    uint32_t sum = 0;
    while (len > 1) {
        sum += *ptr++;
        len -= 2;
    }
    if (len == 1) {
        sum += *reinterpret_cast<const uint8_t*>(ptr);
    }
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    return static_cast<uint16_t>(~sum);
}

bool bring_interface_up(const std::string& ifname, uint8_t mac_out[6], int& ifindex_out) {
    int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;

    ifreq ifr{};
    std::strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);
    if (::ioctl(fd, SIOCGIFFLAGS, &ifr) < 0) {
        ::close(fd);
        return false;
    }
    if (!(ifr.ifr_flags & IFF_UP)) {
        ifr.ifr_flags |= IFF_UP;
        ::ioctl(fd, SIOCSIFFLAGS, &ifr);
    }
    if (::ioctl(fd, SIOCGIFHWADDR, &ifr) < 0) {
        ::close(fd);
        return false;
    }
    std::memcpy(mac_out, ifr.ifr_hwaddr.sa_data, 6);

    if (::ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
        ::close(fd);
        return false;
    }
    ifindex_out = ifr.ifr_ifindex;
    ::close(fd);
    return true;
}

bool send_dhcp_raw(int pkt_fd, int ifindex, const uint8_t mac[6], uint32_t xid,
                   uint8_t msg_type, uint32_t req_ip, uint32_t server_id) {
    DhcpPacket dhcp{};
    dhcp.op = 1; // BOOTREQUEST
    dhcp.htype = 1; // Ethernet
    dhcp.hlen = 6;
    dhcp.xid = htonl(xid);
    dhcp.flags = htons(0x8000); // Broadcast flag
    std::memcpy(dhcp.chaddr, mac, 6);
    dhcp.magic = htonl(DHCP_MAGIC_COOKIE);

    size_t opt_idx = 0;
    dhcp.options[opt_idx++] = 53; // DHCP Message Type
    dhcp.options[opt_idx++] = 1;
    dhcp.options[opt_idx++] = msg_type;

    if (req_ip != 0) {
        dhcp.options[opt_idx++] = 50; // Requested IP Address
        dhcp.options[opt_idx++] = 4;
        std::memcpy(&dhcp.options[opt_idx], &req_ip, 4);
        opt_idx += 4;
    }
    if (server_id != 0) {
        dhcp.options[opt_idx++] = 54; // Server Identifier
        dhcp.options[opt_idx++] = 4;
        std::memcpy(&dhcp.options[opt_idx], &server_id, 4);
        opt_idx += 4;
    }

    // Parameter Request List: Subnet Mask (1), Router (3), DNS (6)
    dhcp.options[opt_idx++] = 55;
    dhcp.options[opt_idx++] = 3;
    dhcp.options[opt_idx++] = 1;
    dhcp.options[opt_idx++] = 3;
    dhcp.options[opt_idx++] = 6;

    dhcp.options[opt_idx++] = 255; // End option

    size_t dhcp_len = offsetof(DhcpPacket, options) + opt_idx;
    if (dhcp_len < 300) dhcp_len = 300; // Минимальная длина BOOTP/DHCP payload

    std::vector<uint8_t> frame(sizeof(iphdr) + sizeof(udphdr) + dhcp_len, 0);
    auto* ip = reinterpret_cast<iphdr*>(frame.data());
    auto* udp = reinterpret_cast<udphdr*>(frame.data() + sizeof(iphdr));
    std::memcpy(frame.data() + sizeof(iphdr) + sizeof(udphdr), &dhcp, dhcp_len);

    ip->version = 4;
    ip->ihl = 5;
    ip->tos = 0;
    ip->tot_len = htons(static_cast<uint16_t>(frame.size()));
    ip->id = htons(static_cast<uint16_t>(xid & 0xFFFF));
    ip->ttl = 64;
    ip->protocol = IPPROTO_UDP;
    ip->saddr = 0;
    ip->daddr = 0xFFFFFFFFu;
    ip->check = ip_checksum(ip, sizeof(iphdr));

    udp->source = htons(DHCP_CLIENT_PORT);
    udp->dest = htons(DHCP_SERVER_PORT);
    udp->len = htons(static_cast<uint16_t>(sizeof(udphdr) + dhcp_len));
    udp->check = 0; // В IPv4 контрольная сумма UDP опциональна

    sockaddr_ll sll{};
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_IP);
    sll.sll_ifindex = ifindex;
    sll.sll_halen = 6;
    std::memset(sll.sll_addr, 0xFF, 6);

    return ::sendto(pkt_fd, frame.data(), frame.size(), 0,
                    reinterpret_cast<sockaddr*>(&sll), sizeof(sll)) >= 0;
}

bool parse_dhcp_reply(const uint8_t* buf, size_t len, uint32_t expected_xid,
                      const uint8_t mac[6], DhcpLease& out) {
    if (len < sizeof(iphdr) + sizeof(udphdr) + offsetof(DhcpPacket, options)) return false;

    const auto* ip = reinterpret_cast<const iphdr*>(buf);
    if (ip->version != 4 || ip->protocol != IPPROTO_UDP) return false;
    size_t ihl = static_cast<size_t>(ip->ihl) * 4;
    if (len < ihl + sizeof(udphdr) + offsetof(DhcpPacket, options)) return false;

    const auto* udp = reinterpret_cast<const udphdr*>(buf + ihl);
    if (ntohs(udp->dest) != DHCP_CLIENT_PORT) return false;

    size_t dhcp_off = ihl + sizeof(udphdr);
    const auto* dhcp = reinterpret_cast<const DhcpPacket*>(buf + dhcp_off);
    if (dhcp->op != 2 || ntohl(dhcp->xid) != expected_xid) return false;
    if (std::memcmp(dhcp->chaddr, mac, 6) != 0) return false;
    if (ntohl(dhcp->magic) != DHCP_MAGIC_COOKIE) return false;

    out = DhcpLease{};
    out.yiaddr = dhcp->yiaddr;

    size_t opts_len = len - (dhcp_off + offsetof(DhcpPacket, options));
    const uint8_t* opts = dhcp->options;
    for (size_t i = 0; i < opts_len;) {
        uint8_t code = opts[i++];
        if (code == 0) continue; // Pad
        if (code == 255) break;  // End
        if (i >= opts_len) break;
        uint8_t olen = opts[i++];
        if (i + olen > opts_len) break;

        if (code == 53 && olen == 1) {
            out.msg_type = opts[i];
        } else if (code == 1 && olen == 4) {
            std::memcpy(&out.subnet_mask, &opts[i], 4);
        } else if (code == 3 && olen >= 4) {
            std::memcpy(&out.router, &opts[i], 4);
        } else if (code == 54 && olen == 4) {
            std::memcpy(&out.server_id, &opts[i], 4);
        } else if (code == 6 && olen >= 4) {
            for (size_t k = 0; k + 4 <= olen; k += 4) {
                uint32_t dns = 0;
                std::memcpy(&dns, &opts[i + k], 4);
                out.dns_servers.push_back(dns);
            }
        }
        i += olen;
    }

    return out.msg_type != 0 && out.yiaddr != 0;
}

void apply_lease_config(const std::string& ifname, const DhcpLease& lease) {
    char ip_str[INET_ADDRSTRLEN]{};
    in_addr ip_a{lease.yiaddr};
    ::inet_ntop(AF_INET, &ip_a, ip_str, sizeof(ip_str));

    int prefix = lease.subnet_mask ? __builtin_popcount(ntohl(lease.subnet_mask)) : 24;
    std::string cidr = std::string(ip_str) + "/" + std::to_string(prefix);

    // Используем уже готовый cmd_ip для настройки адреса и маршрута по умолчанию
    char arg_ip[] = "ip";
    char arg_addr[] = "addr";
    char arg_add[] = "add";
    char arg_dev[] = "dev";
    char* argv_addr[] = {arg_ip, arg_addr, arg_add, cidr.data(), arg_dev, const_cast<char*>(ifname.c_str()), nullptr};
    cmd_ip(6, argv_addr);

    if (lease.router != 0) {
        char gw_str[INET_ADDRSTRLEN]{};
        in_addr gw_a{lease.router};
        ::inet_ntop(AF_INET, &gw_a, gw_str, sizeof(gw_str));

        char arg_route[] = "route";
        char arg_def[] = "default";
        char arg_via[] = "via";
        char* argv_rt[] = {arg_ip, arg_route, arg_add, arg_def, arg_via, gw_str, arg_dev, const_cast<char*>(ifname.c_str()), nullptr};
        cmd_ip(8, argv_rt);
    }

    if (!lease.dns_servers.empty()) {
        std::ofstream resolv("/etc/resolv.conf", std::ios::trunc);
        if (resolv) {
            for (uint32_t dns : lease.dns_servers) {
                char dns_str[INET_ADDRSTRLEN]{};
                in_addr d_a{dns};
                ::inet_ntop(AF_INET, &d_a, dns_str, sizeof(dns_str));
                resolv << "nameserver " << dns_str << '\n';
            }
        }
    }
}

} // namespace

int cmd_dhcp(int argc, char** argv) {
    bool quiet = false;
    std::string ifname;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-q" || arg == "--quiet") {
            quiet = true;
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "Usage: dhcp [-q] <interface>\n");
            return 1;
        } else {
            ifname = arg;
        }
    }

    if (ifname.empty()) {
        std::fprintf(stderr, "Usage: dhcp [-q] <interface>\n");
        return 1;
    }

    uint8_t mac[6]{};
    int ifindex = 0;
    if (!bring_interface_up(ifname, mac, ifindex)) {
        if (!quiet) std::fprintf(stderr, "dhcp: interface '%s' not found\n", ifname.c_str());
        return 1;
    }

    int pkt_fd = ::socket(AF_PACKET, SOCK_DGRAM | SOCK_CLOEXEC, htons(ETH_P_IP));
    if (pkt_fd < 0) {
        if (!quiet) std::perror("dhcp: socket(AF_PACKET)");
        return 1;
    }

    sockaddr_ll bind_addr{};
    bind_addr.sll_family = AF_PACKET;
    bind_addr.sll_protocol = htons(ETH_P_IP);
    bind_addr.sll_ifindex = ifindex;
    if (::bind(pkt_fd, reinterpret_cast<sockaddr*>(&bind_addr), sizeof(bind_addr)) < 0) {
        if (!quiet) std::perror("dhcp: bind");
        ::close(pkt_fd);
        return 1;
    }

    uint32_t xid = static_cast<uint32_t>(::time(nullptr)) ^ (static_cast<uint32_t>(::getpid()) << 16);
    DhcpLease offer{};
    bool got_offer = false;

    for (int attempt = 0; attempt < 4 && !got_offer; ++attempt) {
        if (!quiet) std::printf("dhcp: sending DISCOVER on %s...\n", ifname.c_str());
        send_dhcp_raw(pkt_fd, ifindex, mac, xid, DHCPDISCOVER, 0, 0);

        pollfd pfd{pkt_fd, POLLIN, 0};
        while (::poll(&pfd, 1, 2000) > 0) {
            uint8_t rbuf[1500];
            ssize_t rlen = ::recv(pkt_fd, rbuf, sizeof(rbuf), 0);
            if (rlen > 0 && parse_dhcp_reply(rbuf, static_cast<size_t>(rlen), xid, mac, offer)) {
                if (offer.msg_type == DHCPOFFER) {
                    got_offer = true;
                    break;
                }
            }
        }
    }

    if (!got_offer) {
        if (!quiet) std::fprintf(stderr, "dhcp: no DHCPOFFER received on %s\n", ifname.c_str());
        ::close(pkt_fd);
        return 1;
    }

    DhcpLease ack{};
    bool got_ack = false;
    for (int attempt = 0; attempt < 4 && !got_ack; ++attempt) {
        send_dhcp_raw(pkt_fd, ifindex, mac, xid, DHCPREQUEST, offer.yiaddr, offer.server_id);

        pollfd pfd{pkt_fd, POLLIN, 0};
        while (::poll(&pfd, 1, 2000) > 0) {
            uint8_t rbuf[1500];
            ssize_t rlen = ::recv(pkt_fd, rbuf, sizeof(rbuf), 0);
            if (rlen > 0 && parse_dhcp_reply(rbuf, static_cast<size_t>(rlen), xid, mac, ack)) {
                if (ack.msg_type == DHCPACK) {
                    got_ack = true;
                    break;
                }
            }
        }
    }

    ::close(pkt_fd);

    if (!got_ack) {
        if (!quiet) std::fprintf(stderr, "dhcp: no DHCPACK received on %s\n", ifname.c_str());
        return 1;
    }

    apply_lease_config(ifname, ack);

    if (!quiet) {
        char ip_str[INET_ADDRSTRLEN]{};
        in_addr ip_a{ack.yiaddr};
        ::inet_ntop(AF_INET, &ip_a, ip_str, sizeof(ip_str));
        int prefix = ack.subnet_mask ? __builtin_popcount(ntohl(ack.subnet_mask)) : 24;
        std::printf("dhcp: leased %s/%d on %s\n", ip_str, prefix, ifname.c_str());
    }
    return 0;
}