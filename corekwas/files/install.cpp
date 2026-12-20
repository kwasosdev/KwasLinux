#include "corekwas.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

bool parse_mode(std::string_view s, mode_t& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    std::string tmp(s);
    unsigned long val = std::strtoul(tmp.c_str(), &end, 8);
    if (!end || *end != '\0' || val > 07777) return false;
    out = static_cast<mode_t>(val);
    return true;
}

bool resolve_uid(const std::string& spec, uid_t& out) {
    if (spec.empty()) return false;
    char* end = nullptr;
    unsigned long id = std::strtoul(spec.c_str(), &end, 10);
    if (end && *end == '\0') {
        out = static_cast<uid_t>(id);
        return true;
    }
    if (passwd* pw = ::getpwnam(spec.c_str())) {
        out = pw->pw_uid;
        return true;
    }
    return false;
}

bool resolve_gid(const std::string& spec, gid_t& out) {
    if (spec.empty()) return false;
    char* end = nullptr;
    unsigned long id = std::strtoul(spec.c_str(), &end, 10);
    if (end && *end == '\0') {
        out = static_cast<gid_t>(id);
        return true;
    }
    if (group* gr = ::getgrnam(spec.c_str())) {
        out = gr->gr_gid;
        return true;
    }
    return false;
}

bool install_single_file(const fs::path& src, const fs::path& dst,
                         mode_t mode, bool set_uid, uid_t uid,
                         bool set_gid, gid_t gid, bool verbose) {
    std::error_code ec;
    if (!fs::exists(src, ec) || fs::is_directory(src, ec)) {
        std::fprintf(stderr, "install: cannot stat '%s': invalid source\n", src.c_str());
        return false;
    }

    if (fs::exists(dst, ec) && !fs::is_directory(dst, ec)) {
        ::unlink(dst.c_str());
    }

    std::ifstream in(src, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "install: cannot open '%s': %s\n", src.c_str(), std::strerror(errno));
        return false;
    }

    std::ofstream out(dst, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::fprintf(stderr, "install: cannot create '%s': %s\n", dst.c_str(), std::strerror(errno));
        return false;
    }

    out << in.rdbuf();
    out.close();
    if (!out) {
        std::fprintf(stderr, "install: write failed for '%s'\n", dst.c_str());
        return false;
    }

    if (set_uid || set_gid) {
        if (::chown(dst.c_str(), set_uid ? uid : static_cast<uid_t>(-1),
                    set_gid ? gid : static_cast<gid_t>(-1)) < 0) {
            std::fprintf(stderr, "install: chown '%s': %s\n", dst.c_str(), std::strerror(errno));
        }
    }

    if (::chmod(dst.c_str(), mode) < 0) {
        std::fprintf(stderr, "install: chmod '%s': %s\n", dst.c_str(), std::strerror(errno));
        return false;
    }

    if (verbose) {
        std::printf("'%s' -> '%s'\n", src.c_str(), dst.c_str());
    }
    return true;
}

} // namespace

int cmd_install(int argc, char** argv) {
    bool dir_mode = false;
    bool create_leading = false;
    bool verbose = false;
    bool has_target_dir = false;
    std::string target_dir;
    mode_t mode = 0755;
    bool set_uid = false;
    bool set_gid = false;
    uid_t uid = 0;
    gid_t gid = 0;
    std::vector<std::string> args;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-d" || arg == "--directory") {
            dir_mode = true;
        } else if (arg == "-D") {
            create_leading = true;
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "-p" || arg == "-c" || arg == "-s" || arg == "--strip") {
            // Принимаем стандартные флаги GNU install для совместимости с Makefile
        } else if (arg == "-m" && i + 1 < argc) {
            if (!parse_mode(argv[++i], mode)) {
                std::fprintf(stderr, "install: invalid mode '%s'\n", argv[i]);
                return 1;
            }
        } else if (arg.starts_with("-m") && arg.size() > 2) {
            if (!parse_mode(arg.substr(2), mode)) {
                std::fprintf(stderr, "install: invalid mode '%.*s'\n",
                             static_cast<int>(arg.size() - 2), arg.data() + 2);
                return 1;
            }
        } else if (arg == "-o" && i + 1 < argc) {
            if (!resolve_uid(argv[++i], uid)) {
                std::fprintf(stderr, "install: invalid user '%s'\n", argv[i]);
                return 1;
            }
            set_uid = true;
        } else if (arg == "-g" && i + 1 < argc) {
            if (!resolve_gid(argv[++i], gid)) {
                std::fprintf(stderr, "install: invalid group '%s'\n", argv[i]);
                return 1;
            }
            set_gid = true;
        } else if (arg == "-t" && i + 1 < argc) {
            has_target_dir = true;
            target_dir = argv[++i];
        } else if (arg == "--") {
            for (int k = i + 1; k < argc; ++k) args.emplace_back(argv[k]);
            break;
        } else if (arg.starts_with("-") && arg.size() > 1) {
            std::fprintf(stderr, "install: invalid option -- '%.*s'\n",
                         static_cast<int>(arg.size()), arg.data());
            return 1;
        } else {
            args.emplace_back(arg);
        }
    }

    std::error_code ec;

    if (dir_mode) {
        if (args.empty()) {
            std::fprintf(stderr, "install: missing file operand\n");
            return 1;
        }
        int rc = 0;
        for (const auto& d : args) {
            fs::create_directories(d, ec);
            if (ec) {
                std::fprintf(stderr, "install: cannot create directory '%s': %s\n", d.c_str(), ec.message().c_str());
                rc = 1;
                continue;
            }
            if (set_uid || set_gid) {
                ::chown(d.c_str(), set_uid ? uid : static_cast<uid_t>(-1),
                        set_gid ? gid : static_cast<gid_t>(-1));
            }
            ::chmod(d.c_str(), mode);
            if (verbose) std::printf("install: creating directory '%s'\n", d.c_str());
        }
        return rc;
    }

    if (has_target_dir) {
        if (args.empty()) {
            std::fprintf(stderr, "install: missing file operand\n");
            return 1;
        }
        if (create_leading) fs::create_directories(target_dir, ec);
        int rc = 0;
        for (const auto& src : args) {
            fs::path dst = fs::path(target_dir) / fs::path(src).filename();
            if (!install_single_file(src, dst, mode, set_uid, uid, set_gid, gid, verbose)) rc = 1;
        }
        return rc;
    }

    if (args.size() < 2) {
        std::fprintf(stderr, "install: missing destination file operand\n");
        return 1;
    }

    fs::path dst = args.back();
    args.pop_back();

    if (args.size() > 1 || (fs::exists(dst, ec) && fs::is_directory(dst, ec))) {
        if (create_leading) fs::create_directories(dst, ec);
        int rc = 0;
        for (const auto& src : args) {
            fs::path out_file = dst / fs::path(src).filename();
            if (!install_single_file(src, out_file, mode, set_uid, uid, set_gid, gid, verbose)) rc = 1;
        }
        return rc;
    }

    if (create_leading && dst.has_parent_path()) {
        fs::create_directories(dst.parent_path(), ec);
    }
    return install_single_file(args[0], dst, mode, set_uid, uid, set_gid, gid, verbose) ? 0 : 1;
}
