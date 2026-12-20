#include "kwasutil.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

namespace fs = std::filesystem;

namespace {

struct ParsedUrl {
    bool https = false;
    std::string host;
    std::string port;
    std::string path;

    std::string host_with_port() const {
        bool is_default = (!https && port == "80") || (https && port == "443");
        return is_default ? host : (host + ":" + port);
    }
};

bool parse_url(std::string_view url, ParsedUrl& out) {
    if (url.starts_with("https://")) {
        out.https = true;
        out.port = "443";
        url.remove_prefix(8);
    } else if (url.starts_with("http://")) {
        out.https = false;
        out.port = "80";
        url.remove_prefix(7);
    } else {
        return false;
    }

    auto slash = url.find('/');
    std::string_view hostport = (slash == std::string_view::npos) ? url : url.substr(0, slash);
    out.path = (slash == std::string_view::npos) ? "/" : std::string(url.substr(slash));

    auto colon = hostport.find(':');
    if (colon != std::string_view::npos) {
        out.host = std::string(hostport.substr(0, colon));
        out.port = std::string(hostport.substr(colon + 1));
    } else {
        out.host = std::string(hostport);
    }

    return !out.host.empty() && !out.port.empty();
}

std::string default_filename_from_url(const std::string& url) {
    std::string clean = url;
    auto q = clean.find_first_of("?#");
    if (q != std::string::npos) clean.resize(q);
    while (clean.size() > 1 && clean.back() == '/') clean.pop_back();
    auto slash = clean.find_last_of('/');
    if (slash == std::string::npos || slash + 1 >= clean.size()) return "index.html";
    return clean.substr(slash + 1);
}

std::string to_lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

class Transport {
public:
    virtual ~Transport() = default;
    virtual bool connect(const std::string& host, const std::string& port) = 0;
    virtual bool write_all(const void* buf, size_t len) = 0;
    virtual ssize_t read_some(void* buf, size_t len) = 0;
};

class PlainTransport final : public Transport {
    int fd_ = -1;
public:
    ~PlainTransport() override {
        if (fd_ >= 0) ::close(fd_);
    }

    bool connect(const std::string& host, const std::string& port) override {
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;

        addrinfo* res = nullptr;
        if (::getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0 || !res) {
            return false;
        }

        for (addrinfo* rp = res; rp != nullptr; rp = rp->ai_next) {
            int s = ::socket(rp->ai_family, rp->ai_socktype | SOCK_CLOEXEC, rp->ai_protocol);
            if (s < 0) continue;
            if (::connect(s, rp->ai_addr, rp->ai_addrlen) == 0) {
                fd_ = s;
                break;
            }
            ::close(s);
        }
        ::freeaddrinfo(res);
        return fd_ >= 0;
    }

    bool write_all(const void* buf, size_t len) override {
        const auto* p = static_cast<const uint8_t*>(buf);
        size_t sent = 0;
        while (sent < len) {
            ssize_t n = ::send(fd_, p + sent, len - sent, 0);
            if (n <= 0) {
                if (n < 0 && errno == EINTR) continue;
                return false;
            }
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    ssize_t read_some(void* buf, size_t len) override {
        for (;;) {
            ssize_t n = ::recv(fd_, buf, len, 0);
            if (n < 0 && errno == EINTR) continue;
            return n;
        }
    }
};

class TlsTransport final : public Transport {
    mbedtls_net_context net_{};
    mbedtls_entropy_context entropy_{};
    mbedtls_ctr_drbg_context ctr_drbg_{};
    mbedtls_ssl_context ssl_{};
    mbedtls_ssl_config conf_{};
    mbedtls_x509_crt cacert_{};
    bool initialized_ = false;
    bool insecure_ = false;

public:
    explicit TlsTransport(bool insecure) : insecure_(insecure) {
        mbedtls_net_init(&net_);
        mbedtls_entropy_init(&entropy_);
        mbedtls_ctr_drbg_init(&ctr_drbg_);
        mbedtls_ssl_init(&ssl_);
        mbedtls_ssl_config_init(&conf_);
        mbedtls_x509_crt_init(&cacert_);
        initialized_ = true;
    }

    ~TlsTransport() override {
        if (!initialized_) return;
        mbedtls_ssl_close_notify(&ssl_);
        mbedtls_x509_crt_free(&cacert_);
        mbedtls_ssl_free(&ssl_);
        mbedtls_ssl_config_free(&conf_);
        mbedtls_ctr_drbg_free(&ctr_drbg_);
        mbedtls_entropy_free(&entropy_);
        mbedtls_net_free(&net_);
    }

    bool connect(const std::string& host, const std::string& port) override {
        const char* pers = "kwas_fetch";
        if (mbedtls_ctr_drbg_seed(&ctr_drbg_, mbedtls_entropy_func, &entropy_,
                                  reinterpret_cast<const unsigned char*>(pers),
                                  std::strlen(pers)) != 0) {
            return false;
        }

        if (mbedtls_net_connect(&net_, host.c_str(), port.c_str(), MBEDTLS_NET_PROTO_TCP) != 0) {
            return false;
        }

        if (mbedtls_ssl_config_defaults(&conf_, MBEDTLS_SSL_IS_CLIENT,
                                        MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
            return false;
        }

        std::error_code ec;
        if (!insecure_ &&
            fs::exists("/etc/ssl/certs/ca-certificates.crt", ec) &&
            mbedtls_x509_crt_parse_file(&cacert_, "/etc/ssl/certs/ca-certificates.crt") == 0) {
            mbedtls_ssl_conf_ca_chain(&conf_, &cacert_, nullptr);
            mbedtls_ssl_conf_authmode(&conf_, MBEDTLS_SSL_VERIFY_REQUIRED);
        } else {
            mbedtls_ssl_conf_authmode(&conf_, MBEDTLS_SSL_VERIFY_NONE);
        }

        mbedtls_ssl_conf_rng(&conf_, mbedtls_ctr_drbg_random, &ctr_drbg_);
        if (mbedtls_ssl_setup(&ssl_, &conf_) != 0) return false;
        if (mbedtls_ssl_set_hostname(&ssl_, host.c_str()) != 0) return false;

        mbedtls_ssl_set_bio(&ssl_, &net_, mbedtls_net_send, mbedtls_net_recv, nullptr);

        int ret = 0;
        while ((ret = mbedtls_ssl_handshake(&ssl_)) != 0) {
            if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
                return false;
            }
        }
        return true;
    }

    bool write_all(const void* buf, size_t len) override {
        const auto* p = static_cast<const unsigned char*>(buf);
        size_t sent = 0;
        while (sent < len) {
            int n = mbedtls_ssl_write(&ssl_, p + sent, len - sent);
            if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            if (n <= 0) return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    ssize_t read_some(void* buf, size_t len) override {
        for (;;) {
            int n = mbedtls_ssl_read(&ssl_, static_cast<unsigned char*>(buf), len);
            if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            if (n == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || n == 0) return 0;
            if (n < 0) return -1;
            return n;
        }
    }
};

struct FetchOptions {
    std::string url;
    std::string output_path;
    bool to_stdout = false;
    bool quiet = false;
    bool head_only = false;
    bool fail_on_http_err = false;
    bool insecure = false;
};

int perform_fetch(const FetchOptions& opts) {
    std::string current_url = opts.url;

    for (int redirect = 0; redirect < 10; ++redirect) {
        ParsedUrl u;
        if (!parse_url(current_url, u)) {
            if (!opts.quiet) std::fprintf(stderr, "fetch: invalid URL '%s'\n", current_url.c_str());
            return 1;
        }

        std::unique_ptr<Transport> tr;
        if (u.https) {
            tr = std::make_unique<TlsTransport>(opts.insecure);
        } else {
            tr = std::make_unique<PlainTransport>();
        }
        if (!tr->connect(u.host, u.port)) {
            if (!opts.quiet) std::fprintf(stderr, "fetch: failed to connect to %s:%s\n", u.host.c_str(), u.port.c_str());
            return 1;
        }

        std::string req = (opts.head_only ? "HEAD " : "GET ") + u.path + " HTTP/1.1\r\n" +
                          "Host: " + u.host_with_port() + "\r\n" +
                          "User-Agent: kwaslinux-fetch/1.0\r\n" +
                          "Accept: */*\r\n" +
                          "Connection: close\r\n\r\n";

        if (!tr->write_all(req.data(), req.size())) {
            if (!opts.quiet) std::fprintf(stderr, "fetch: failed to send HTTP request\n");
            return 1;
        }

        std::string header_buf;
        std::vector<uint8_t> initial_body;
        char chunk[8192];
        size_t hdr_end = std::string::npos;

        while (hdr_end == std::string::npos) {
            ssize_t n = tr->read_some(chunk, sizeof(chunk));
            if (n <= 0) break;
            header_buf.append(chunk, static_cast<size_t>(n));
            hdr_end = header_buf.find("\r\n\r\n");
            if (header_buf.size() > 65536) break;
        }

        if (hdr_end + 4 < header_buf.size()) {
            initial_body.assign(header_buf.begin() + static_cast<long>(hdr_end + 4), header_buf.end());
        }
        header_buf.resize(hdr_end);

        // Разбор строки статуса и заголовков
        auto first_crlf = header_buf.find("\r\n");
        std::string status_line = (first_crlf == std::string::npos) ? header_buf : header_buf.substr(0, first_crlf);
        int status_code = 0;
        std::sscanf(status_line.c_str(), "HTTP/%*d.%*d %d", &status_code);

        std::string location;
        bool chunked = false;
        int64_t content_length = -1;

        size_t pos = (first_crlf == std::string::npos) ? header_buf.size() : first_crlf + 2;
        while (pos < header_buf.size()) {
            auto next_crlf = header_buf.find("\r\n", pos);
            std::string_view line = (next_crlf == std::string::npos)
                                        ? std::string_view(header_buf).substr(pos)
                                        : std::string_view(header_buf).substr(pos, next_crlf - pos);
            auto colon = line.find(':');
            if (colon != std::string_view::npos) {
                std::string k = to_lower(line.substr(0, colon));
                std::string_view v = line.substr(colon + 1);
                while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.remove_prefix(1);

                if (k == "location") {
                    location = std::string(v);
                } else if (k == "transfer-encoding" && to_lower(v).find("chunked") != std::string::npos) {
                    chunked = true;
                } else if (k == "content-length") {
                    content_length = std::strtoll(std::string(v).c_str(), nullptr, 10);
                }
            }
            if (next_crlf == std::string::npos) break;
            pos = next_crlf + 2;
        }

        if ((status_code == 301 || status_code == 302 || status_code == 303 ||
             status_code == 307 || status_code == 308) && !location.empty()) {
            std::string base = (u.https ? "https://" : "http://") + u.host_with_port();
            if (location.starts_with("http://") || location.starts_with("https://")) {
                current_url = location;
            } else if (location.starts_with("/")) {
                current_url = base + location;
            } else {
                current_url = base + "/" + location;
            }
            continue;
        }

        if (opts.head_only) {
            if (!opts.quiet) std::printf("%s\n", header_buf.c_str());
            return (status_code >= 200 && status_code < 400) ? 0 : 1;
        }

        if (opts.fail_on_http_err && status_code >= 400) {
            if (!opts.quiet) std::fprintf(stderr, "fetch: HTTP error %d\n", status_code);
            return 1;
        }

        std::ofstream fout;
        std::ostream* out = &std::cout;
        std::string target_file = opts.output_path.empty() ? default_filename_from_url(current_url) : opts.output_path;

        if (!opts.to_stdout) {
            fout.open(target_file, std::ios::binary | std::ios::trunc);
            if (!fout) {
                if (!opts.quiet) std::fprintf(stderr, "fetch: cannot create '%s'\n", target_file.c_str());
                return 1;
            }
            out = &fout;
        }

        uint64_t total_written = 0;
        auto write_out = [&](const void* data, size_t len) {
            if (len == 0) return;
            out->write(static_cast<const char*>(data), static_cast<std::streamsize>(len));
            total_written += len;
            if (!opts.quiet && !opts.to_stdout) {
                if (content_length > 0) {
                    int pct = static_cast<int>((total_written * 100) / static_cast<uint64_t>(content_length));
                    std::fprintf(stderr, "\r  %-28s %3d%% (%llu / %lld bytes)",
                                 target_file.c_str(), pct,
                                 static_cast<unsigned long long>(total_written),
                                 static_cast<long long>(content_length));
                } else {
                    std::fprintf(stderr, "\r  %-28s %llu bytes",
                                 target_file.c_str(),
                                 static_cast<unsigned long long>(total_written));
                }
            }
        };

        if (!chunked) {
            if (!initial_body.empty()) {
                write_out(initial_body.data(), initial_body.size());
            }
            while (content_length < 0 || total_written < static_cast<uint64_t>(content_length)) {
                ssize_t n = tr->read_some(chunk, sizeof(chunk));
                if (n <= 0) break;
                write_out(chunk, static_cast<size_t>(n));
            }
        } else {
            // Декодирование Transfer-Encoding: chunked
            std::string stream_buf(reinterpret_cast<const char*>(initial_body.data()), initial_body.size());
            auto refill = [&]() -> bool {
                ssize_t n = tr->read_some(chunk, sizeof(chunk));
                if (n <= 0) return false;
                stream_buf.append(chunk, static_cast<size_t>(n));
                return true;
            };

            for (;;) {
                size_t line_end = std::string::npos;
                while ((line_end = stream_buf.find("\r\n")) == std::string::npos) {
                    if (!refill()) break;
                }
                if (line_end == std::string::npos) break;

                std::string hex_len = stream_buf.substr(0, line_end);
                auto semi = hex_len.find(';');
                if (semi != std::string::npos) hex_len.resize(semi);
                size_t chunk_sz = static_cast<size_t>(std::strtoull(hex_len.c_str(), nullptr, 16));
                stream_buf.erase(0, line_end + 2);

                if (chunk_sz == 0) break;

                while (stream_buf.size() < chunk_sz + 2) {
                    if (!refill()) break;
                }
                if (stream_buf.size() < chunk_sz) break;

                write_out(stream_buf.data(), chunk_sz);
                size_t erase_len = (stream_buf.size() >= chunk_sz + 2) ? (chunk_sz + 2) : chunk_sz;
                stream_buf.erase(0, erase_len);
            }
        }

        if (!opts.quiet && !opts.to_stdout) {
            std::fprintf(stderr, "\n");
        }
        return (status_code >= 200 && status_code < 400) ? 0 : 1;
    }

    if (!opts.quiet) std::fprintf(stderr, "fetch: too many redirects\n");
    return 1;
}

} // namespace

int cmd_fetch(int argc, char** argv) {
    FetchOptions opts;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            opts.output_path = argv[++i];
            if (opts.output_path == "-") opts.to_stdout = true;
        } else if (arg == "-q") {
            opts.quiet = true;
        } else if (arg == "-k") {
            opts.insecure = true;
        } else if (!arg.starts_with("-")) {
            opts.url = arg;
        }
    }
    if (opts.url.empty()) {
        std::fprintf(stderr, "Usage: fetch [-q] [-k] [-o file|-] <url>\n");
        return 1;
    }
    return perform_fetch(opts);
}

int cmd_wget(int argc, char** argv) {
    FetchOptions opts;
    opts.fail_on_http_err = true;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if ((arg == "-O" || arg == "--output-document") && i + 1 < argc) {
            opts.output_path = argv[++i];
            if (opts.output_path == "-") opts.to_stdout = true;
        } else if (arg == "-q" || arg == "--quiet") {
            opts.quiet = true;
        } else if (arg == "--spider") {
            opts.head_only = true;
        } else if (arg == "--no-check-certificate") {
            opts.insecure = true;
        } else if (arg == "--show-progress" || arg == "-c") {
            // Совместимость со скриптами
        } else if (!arg.starts_with("-")) {
            opts.url = arg;
        }
    }
    if (opts.url.empty()) {
        std::fprintf(stderr, "Usage: wget [-q] [--spider] [--no-check-certificate] [-O file|-] <url>\n");
        return 1;
    }
    return perform_fetch(opts);
}

int cmd_curl(int argc, char** argv) {
    FetchOptions opts;
    opts.to_stdout = true; // curl по умолчанию выводит в stdout
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            opts.output_path = argv[++i];
            opts.to_stdout = (opts.output_path == "-");
        } else if (arg == "-O" || arg == "--remote-name") {
            opts.to_stdout = false;
        } else if (arg == "-s" || arg == "--silent") {
            opts.quiet = true;
        } else if (arg == "-f" || arg == "--fail") {
            opts.fail_on_http_err = true;
        } else if (arg == "-I" || arg == "--head") {
            opts.head_only = true;
        } else if (arg == "-k" || arg == "--insecure") {
            opts.insecure = true;
        } else if (arg == "-L" || arg == "-S") {
            // Редиректы и TLS включены по умолчанию
        } else if (!arg.starts_with("-")) {
            opts.url = arg;
        }
    }
    if (opts.url.empty()) {
        std::fprintf(stderr, "Usage: curl [-s] [-f] [-L] [-k] [-I] [-O] [-o file] <url>\n");
        return 1;
    }
    return perform_fetch(opts);
}