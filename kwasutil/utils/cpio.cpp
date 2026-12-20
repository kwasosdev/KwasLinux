#include "kwasutil.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

constexpr char NEWC_MAGIC[] = "070701";

void write_pad4(std::ostream& out, size_t count) {
    size_t rem = count % 4;
    if (rem == 0) return;
    char zeros[4]{};
    out.write(zeros, static_cast<std::streamsize>(4 - rem));
}

void write_newc_header(std::ostream& out, const struct stat& st, uint32_t ino,
                       uint32_t filesize, uint32_t namesize) {
    char hdr[111]{};
    std::snprintf(hdr, sizeof(hdr),
                  "%s%08x%08x%08x%08x%08x%08x%08x%08x%08x%08x%08x%08x%08x",
                  NEWC_MAGIC,
                  ino,
                  static_cast<uint32_t>(st.st_mode),
                  static_cast<uint32_t>(st.st_uid),
                  static_cast<uint32_t>(st.st_gid),
                  static_cast<uint32_t>(st.st_nlink),
                  static_cast<uint32_t>(st.st_mtime),
                  filesize,
                  static_cast<uint32_t>(major(st.st_dev)),
                  static_cast<uint32_t>(minor(st.st_dev)),
                  static_cast<uint32_t>(major(st.st_rdev)),
                  static_cast<uint32_t>(minor(st.st_rdev)),
                  namesize,
                  0u);
    out.write(hdr, 110);
}

int cpio_create(bool null_delim, bool quiet) {
    std::vector<std::string> paths;
    if (null_delim) {
        std::string item;
        while (std::getline(std::cin, item, '\0')) {
            if (!item.empty()) paths.push_back(std::move(item));
        }
    } else {
        std::string item;
        while (std::getline(std::cin, item)) {
            if (!item.empty()) paths.push_back(std::move(item));
        }
    }

    uint32_t next_ino = 1;
    uint64_t total_bytes = 0;

    for (const auto& raw_path : paths) {
        std::string clean = raw_path;
        while (clean.size() > 1 && clean.back() == '/') clean.pop_back();
        if (clean == ".") continue;

        std::string arc_name = clean;
        if (arc_name.starts_with("./")) arc_name.erase(0, 2);

        struct stat st{};
        if (::lstat(clean.c_str(), &st) < 0) {
            std::fprintf(stderr, "cpio: %s: %s\n", clean.c_str(), std::strerror(errno));
            continue;
        }

        uint32_t namesize = static_cast<uint32_t>(arc_name.size() + 1);

        if (S_ISREG(st.st_mode)) {
            uint32_t fsize = static_cast<uint32_t>(st.st_size);
            write_newc_header(std::cout, st, next_ino++, fsize, namesize);
            std::cout.write(arc_name.c_str(), namesize);
            write_pad4(std::cout, 110 + namesize);

            std::ifstream in(clean, std::ios::binary);
            std::vector<char> buf(65536);
            uint32_t written = 0;
            while (in && written < fsize) {
                in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
                std::streamsize got = in.gcount();
                if (got <= 0) break;
                std::cout.write(buf.data(), got);
                written += static_cast<uint32_t>(got);
            }
            while (written < fsize) {
                std::cout.put('\0');
                ++written;
            }
            write_pad4(std::cout, fsize);
            total_bytes += 110 + namesize + fsize;
        } else if (S_ISLNK(st.st_mode)) {
            char link_target[4096]{};
            ssize_t llen = ::readlink(clean.c_str(), link_target, sizeof(link_target) - 1);
            if (llen < 0) continue;
            uint32_t fsize = static_cast<uint32_t>(llen);

            write_newc_header(std::cout, st, next_ino++, fsize, namesize);
            std::cout.write(arc_name.c_str(), namesize);
            write_pad4(std::cout, 110 + namesize);

            std::cout.write(link_target, fsize);
            write_pad4(std::cout, fsize);
            total_bytes += 110 + namesize + fsize;
        } else if (S_ISDIR(st.st_mode)) {
            write_newc_header(std::cout, st, next_ino++, 0, namesize);
            std::cout.write(arc_name.c_str(), namesize);
            write_pad4(std::cout, 110 + namesize);
            total_bytes += 110 + namesize;
        }
    }

    // Финальная запись TRAILER!!!
    struct stat empty_st{};
    empty_st.st_nlink = 1;
    const std::string trailer = "TRAILER!!!";
    uint32_t tsize = static_cast<uint32_t>(trailer.size() + 1);
    write_newc_header(std::cout, empty_st, 0, 0, tsize);
    std::cout.write(trailer.c_str(), tsize);
    write_pad4(std::cout, 110 + tsize);

    // Добиваем до кратности 512 байт (стандартный блок cpio)
    size_t pos = static_cast<size_t>(std::cout.tellp());
    if (pos % 512 != 0) {
        std::vector<char> pad(512 - (pos % 512), '\0');
        std::cout.write(pad.data(), static_cast<std::streamsize>(pad.size()));
    }
    std::cout.flush();

    if (!quiet) {
        std::fprintf(stderr, "%llu blocks\n", static_cast<unsigned long long>((total_bytes + 511) / 512));
    }
    return 0;
}

uint32_t parse_hex8(const char* p) {
    char buf[9]{};
    std::memcpy(buf, p, 8);
    return static_cast<uint32_t>(std::strtoul(buf, nullptr, 16));
}

void skip_pad4(std::istream& in, size_t count) {
    size_t rem = count % 4;
    if (rem != 0) in.ignore(static_cast<std::streamsize>(4 - rem));
}

int cpio_extract(bool make_dirs, bool quiet) {
    std::error_code ec;
    for (;;) {
        char hdr[110];
        std::cin.read(hdr, 110);
        if (std::cin.gcount() < 110) break;

        if (std::memcmp(hdr, "070701", 6) != 0 && std::memcmp(hdr, "070702", 6) != 0) {
            std::fprintf(stderr, "cpio: invalid newc header magic\n");
            return 1;
        }

        uint32_t mode = parse_hex8(hdr + 14);
        uint32_t filesize = parse_hex8(hdr + 54);
        uint32_t namesize = parse_hex8(hdr + 94);

        if (namesize == 0 || namesize > 65536) return 1;
        std::string name(namesize, '\0');
        std::cin.read(name.data(), namesize);
        skip_pad4(std::cin, 110 + namesize);
        if (!name.empty() && name.back() == '\0') name.pop_back();

        if (name == "TRAILER!!!") break;

        fs::path out_path(name);
        if (make_dirs && out_path.has_parent_path()) {
            fs::create_directories(out_path.parent_path(), ec);
        }

        if (S_ISDIR(mode)) {
            fs::create_directories(out_path, ec);
            ::chmod(out_path.c_str(), mode & 07777);
        } else if (S_ISLNK(mode)) {
            std::string target(filesize, '\0');
            std::cin.read(target.data(), filesize);
            skip_pad4(std::cin, filesize);
            fs::remove(out_path, ec);
            ::symlink(target.c_str(), out_path.c_str());
        } else if (S_ISREG(mode)) {
            fs::remove(out_path, ec);
            std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
            std::vector<char> buf(65536);
            uint32_t left = filesize;
            while (left > 0 && std::cin) {
                uint32_t chunk = (left < buf.size()) ? left : static_cast<uint32_t>(buf.size());
                std::cin.read(buf.data(), chunk);
                std::streamsize got = std::cin.gcount();
                if (got <= 0) break;
                if (out) out.write(buf.data(), got);
                left -= static_cast<uint32_t>(got);
            }
            out.close();
            skip_pad4(std::cin, filesize);
            ::chmod(out_path.c_str(), mode & 07777);
        } else {
            std::cin.ignore(filesize);
            skip_pad4(std::cin, filesize);
        }

        if (!quiet) {
            std::fprintf(stderr, "%s\n", name.c_str());
        }
    }
    return 0;
}

} // namespace

int cmd_cpio(int argc, char** argv) {
    char mode = 0; // 'o' или 'i'
    bool null_delim = false;
    bool make_dirs = false;
    bool quiet = false;
    std::string fmt = "newc";

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-o" || arg == "--create") {
            mode = 'o';
        } else if (arg == "-i" || arg == "--extract") {
            mode = 'i';
        } else if (arg == "--null" || arg == "-0") {
            null_delim = true;
        } else if (arg == "--quiet") {
            quiet = true;
        } else if (arg == "-H" && i + 1 < argc) {
            fmt = argv[++i];
        } else if (arg.starts_with("--format=")) {
            fmt = arg.substr(9);
        } else if (arg.starts_with("-") && !arg.starts_with("--")) {
            for (size_t j = 1; j < arg.size(); ++j) {
                if (arg[j] == 'o') mode = 'o';
                else if (arg[j] == 'i') mode = 'i';
                else if (arg[j] == '0') null_delim = true;
                else if (arg[j] == 'd') make_dirs = true;
                else if (arg[j] == 'u') {} // overwrite по умолчанию
                else if (arg[j] == 'v') quiet = false;
                else if (arg[j] == 'H' && j + 1 == arg.size() && i + 1 < argc) {
                    fmt = argv[++i];
                }
            }
        }
    }

    if (fmt != "newc") {
        std::fprintf(stderr, "cpio: only '-H newc' format is supported\n");
        return 1;
    }
    if (mode == 'o') return cpio_create(null_delim, quiet);
    if (mode == 'i') return cpio_extract(make_dirs, quiet);

    std::fprintf(stderr, "Usage: cpio -o|-i [-H newc] [--null] [-d] [--quiet]\n");
    return 1;
}
