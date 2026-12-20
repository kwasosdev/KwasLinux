#include "kwasutil.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <netdb.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <poll.h>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

namespace {

volatile sig_atomic_t stop_ping = 0;

void handle_sigint(int) {
    stop_ping = 1;
}

uint16_t icmp_checksum(const void* data, size_t len) {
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

} // namespace

int cmd_ping(int argc, char** argv) {
    int max_count = 4;
    std::string target;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-c" && i + 1 < argc) {
            max_count = std::atoi(argv[++i]);
            if (max_count <= 0) max_count = 1;
        } else if (arg == "-t") {
            max_count = 0;
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "Usage: ping [-c count] [-t] <host>\n");
            return 1;
        } else {
            target = arg;
        }
    }

    if (target.empty()) {
        std::fprintf(stderr, "Usage: ping [-c count] [-t] <host>\n");
        return 1;
    }

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_RAW;

    addrinfo* res = nullptr;
    int gai = ::getaddrinfo(target.c_str(), nullptr, &hints, &res);
    if (gai != 0 || !res) {
        std::fprintf(stderr, "ping: %s: %s\n", target.c_str(), ::gai_strerror(gai));
        return 1;
    }

    sockaddr_in dst_addr = *reinterpret_cast<sockaddr_in*>(res->ai_addr);
    ::freeaddrinfo(res);

    char dst_ip[INET_ADDRSTRLEN]{};
    ::inet_ntop(AF_INET, &dst_addr.sin_addr, dst_ip, sizeof(dst_ip));

    int sock = ::socket(AF_INET, SOCK_RAW | SOCK_CLOEXEC, IPPROTO_ICMP);
    if (sock < 0) {
        std::perror("ping: socket(IPPROTO_ICMP)");
        return 1;
    }

    stop_ping = 0;
    ::signal(SIGINT, handle_sigint);

    uint16_t ident = static_cast<uint16_t>(::getpid() & 0xFFFF);
    constexpr size_t PAYLOAD_SIZE = 56;
    uint8_t pkt[sizeof(icmphdr) + PAYLOAD_SIZE]{};

    std::printf("PING %s (%s) %zu(%zu) bytes of data.\n",
                target.c_str(), dst_ip, PAYLOAD_SIZE, sizeof(pkt) + 20);

    int transmitted = 0;
    int received = 0;

    for (int seq = 1; !stop_ping && (max_count == 0 || seq <= max_count); ++seq) {
        std::memset(pkt, 0, sizeof(pkt));
        auto* hdr = reinterpret_cast<icmphdr*>(pkt);
        hdr->type = ICMP_ECHO;
        hdr->code = 0;
        hdr->un.echo.id = htons(ident);
        hdr->un.echo.sequence = htons(static_cast<uint16_t>(seq));
        std::memset(pkt + sizeof(icmphdr), 0x42, PAYLOAD_SIZE);
        hdr->checksum = icmp_checksum(pkt, sizeof(pkt));

        auto t0 = std::chrono::steady_clock::now();
        if (::sendto(sock, pkt, sizeof(pkt), 0,
                     reinterpret_cast<sockaddr*>(&dst_addr), sizeof(dst_addr)) < 0) {
            std::perror("ping: sendto");
            break;
        }
        ++transmitted;

        pollfd pfd{sock, POLLIN, 0};
        bool got_reply = false;
        while (!stop_ping) {
            int pr = ::poll(&pfd, 1, 1000);
            if (pr <= 0) break;

            uint8_t rbuf[1500];
            sockaddr_in from{};
            socklen_t fromlen = sizeof(from);
            ssize_t rlen = ::recvfrom(sock, rbuf, sizeof(rbuf), 0,
                                      reinterpret_cast<sockaddr*>(&from), &fromlen);
            if (rlen < static_cast<ssize_t>(sizeof(iphdr) + sizeof(icmphdr))) continue;

            auto* ip = reinterpret_cast<iphdr*>(rbuf);
            size_t ihl = static_cast<size_t>(ip->ihl) * 4;
            if (rlen < static_cast<ssize_t>(ihl + sizeof(icmphdr))) continue;

            auto* ricmp = reinterpret_cast<icmphdr*>(rbuf + ihl);
            if (ricmp->type == ICMP_ECHOREPLY &&
                ntohs(ricmp->un.echo.id) == ident &&
                ntohs(ricmp->un.echo.sequence) == static_cast<uint16_t>(seq)) {
                auto t1 = std::chrono::steady_clock::now();
                double rtt_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
                size_t icmp_bytes = static_cast<size_t>(rlen) - ihl;
                std::printf("%zu bytes from %s: icmp_seq=%d ttl=%u time=%.2f ms\n",
                            icmp_bytes, dst_ip, seq, ip->ttl, rtt_ms);
                ++received;
                got_reply = true;
                break;
            }
        }

        if (!got_reply && !stop_ping) {
            std::printf("Request timeout for icmp_seq %d\n", seq);
        }

        if (!stop_ping && (max_count == 0 || seq < max_count)) {
            ::sleep(1);
        }
    }

    ::close(sock);

    int loss = (transmitted > 0) ? ((transmitted - received) * 100 / transmitted) : 0;
    std::printf("\n--- %s ping statistics ---\n", target.c_str());
    std::printf("%d packets transmitted, %d received, %d%% packet loss\n",
                transmitted, received, loss);

    return (received > 0) ? 0 : 1;
}