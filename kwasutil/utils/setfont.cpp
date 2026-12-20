#include "kwasutil.hpp"

#include <cerrno>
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
#include <linux/kd.h>
#include <sys/ioctl.h>

namespace fs = std::filesystem;

namespace {

constexpr uint8_t PSF1_MAGIC0 = 0x36;
constexpr uint8_t PSF1_MAGIC1 = 0x04;
constexpr uint8_t PSF1_MODE512 = 0x01;

constexpr uint32_t PSF2_MAGIC = 0x864ab572;

uint32_t read_le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::string resolve_font_path(std::string_view arg) {
    fs::path p(arg);
    std::error_code ec;
    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) {
        return p.string();
    }

    const fs::path base = "/usr/share/consolefonts";
    for (const auto& candidate : {
             base / p,
             base / (std::string(arg) + ".psf"),
             base / (std::string(arg) + ".psfu")
         }) {
        if (fs::exists(candidate, ec) && fs::is_regular_file(candidate, ec)) {
            return candidate.string();
        }
    }
    return {};
}

bool apply_psf_to_tty(const std::string& path, const std::string& tty_path, bool quiet) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (!quiet) std::fprintf(stderr, "setfont: cannot open '%s'\n", path.c_str());
        return false;
    }

    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (data.size() < 4) {
        if (!quiet) std::fprintf(stderr, "setfont: invalid font file '%s'\n", path.c_str());
        return false;
    }

    uint32_t glyph_count = 0;
    uint32_t width = 8;
    uint32_t height = 0;
    uint32_t char_size = 0;
    size_t offset = 0;

    if (data[0] == PSF1_MAGIC0 && data[1] == PSF1_MAGIC1) {
        uint8_t mode = data[2];
        height = data[3];
        width = 8;
        char_size = height;
        glyph_count = (mode & PSF1_MODE512) ? 512 : 256;
        offset = 4;
    } else if (data.size() >= 32 && read_le32(data.data()) == PSF2_MAGIC) {
        uint32_t hdr_size = read_le32(data.data() + 8);
        glyph_count = read_le32(data.data() + 16);
        char_size = read_le32(data.data() + 20);
        height = read_le32(data.data() + 24);
        width = read_le32(data.data() + 28);
        offset = hdr_size;
    } else {
        if (!quiet) std::fprintf(stderr, "setfont: unsupported font format in '%s'\n", path.c_str());
        return false;
    }

    if (width == 0 || height == 0 || width > 32 || height > 32 || glyph_count == 0 || glyph_count > 512) {
        if (!quiet) std::fprintf(stderr, "setfont: invalid font geometry (%ux%u, %u glyphs)\n", width, height, glyph_count);
        return false;
    }

    size_t needed = offset + static_cast<size_t>(glyph_count) * char_size;
    if (data.size() < needed) {
        if (!quiet) std::fprintf(stderr, "setfont: truncated font file '%s'\n", path.c_str());
        return false;
    }

    // В KD_FONT_OP_SET ядро всегда читает глифы с шагом 32 строки * 32 байта (1024 байта на символ)
    uint32_t row_bytes = (width + 7) / 8;
    std::vector<uint8_t> kern_buf(static_cast<size_t>(glyph_count) * 32 * 32, 0);

    for (uint32_t g = 0; g < glyph_count; ++g) {
        const uint8_t* src_glyph = data.data() + offset + static_cast<size_t>(g) * char_size;
        uint8_t* dst_glyph = kern_buf.data() + static_cast<size_t>(g) * 32 * 32;
        for (uint32_t r = 0; r < height; ++r) {
            for (uint32_t b = 0; b < row_bytes && b < 4; ++b) {
                dst_glyph[r * 32 + b] = src_glyph[r * row_bytes + b];
            }
        }
    }

    int fd = ::open(tty_path.c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        if (!quiet) std::fprintf(stderr, "setfont: cannot open %s: %s\n", tty_path.c_str(), std::strerror(errno));
        return false;
    }

    console_font_op op{};
    op.op = KD_FONT_OP_SET;
    op.flags = 0;
    op.width = width;
    op.height = height;
    op.charcount = glyph_count;
    op.data = kern_buf.data();

    int rc = ::ioctl(fd, KDFONTOP, &op);
    int err = errno;
    ::close(fd);

    if (rc < 0) {
        if (!quiet) std::fprintf(stderr, "setfont: KDFONTOP failed: %s\n", std::strerror(err));
        return false;
    }
    return true;
}

} // namespace

int cmd_setfont(int argc, char** argv) {
    bool quiet = false;
    std::string tty_path = "/dev/tty0";
    std::string font_arg;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-q" || arg == "--quiet") {
            quiet = true;
        } else if (arg == "-C" && i + 1 < argc) {
            tty_path = argv[++i];
        } else if (arg == "-l" || arg == "--list") {
            std::error_code ec;
            for (const auto& entry : fs::directory_iterator("/usr/share/consolefonts", ec)) {
                std::printf("%s\n", entry.path().stem().string().c_str());
            }
            return 0;
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "Usage: setfont [-q] [-C /dev/ttyN] [-l] <font_name|path.psf>\n");
            return 1;
        } else {
            font_arg = arg;
        }
    }

    if (font_arg.empty()) {
        std::fprintf(stderr, "Usage: setfont [-q] [-C /dev/ttyN] [-l] <font_name|path.psf>\n");
        return 1;
    }

    std::string path = resolve_font_path(font_arg);
    if (path.empty()) {
        if (!quiet) std::fprintf(stderr, "setfont: font '%s' not found\n", font_arg.c_str());
        return 1;
    }

    return apply_psf_to_tty(path, tty_path, quiet) ? 0 : 1;
}
