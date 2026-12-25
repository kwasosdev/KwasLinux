#include "corekwas.hpp"

#include <cstdio>
#include <string_view>

namespace {

struct Applet {
    std::string_view name;
    int (*fn)(int, char**);
};

constexpr Applet applets[] = {
    {"cat",   cmd_cat},
    {"chmod", cmd_chmod},
    {"cp",    cmd_cp},
    {"echo",  cmd_echo},
    {"head",  cmd_head},
    {"ln",    cmd_ln},
    {"ls",    cmd_ls},
    {"mkdir", cmd_mkdir},
    {"mv",    cmd_mv},
    {"rm",    cmd_rm},
    {"rmdir", cmd_rmdir},
    {"tail",  cmd_tail},
    {"touch", cmd_touch},
    {"wc",    cmd_wc},
    {"basename", cmd_basename},
    {"dirname",  cmd_dirname},
    {"env",      cmd_env},
    {"install",  cmd_install},
    {"printf",   cmd_printf},
    {"[",        cmd_test},
    {"cut",      cmd_cut},
    {"false",    cmd_false},
    {"id",       cmd_id},
    {"pwd",      cmd_pwd},
    {"sleep",    cmd_sleep},
    {"sort",     cmd_sort},
    {"test",     cmd_test},
    {"tr",       cmd_tr},
    {"true",     cmd_true},
    {"uniq",     cmd_uniq},
    {"nproc",    cmd_nproc},
    {"which",    cmd_which},
    {"mktemp",   cmd_mktemp},
    {"du",       cmd_du},
};

std::string_view basename_sv(std::string_view path) noexcept {
    if (auto pos = path.find_last_of('/'); pos != std::string_view::npos) {
        return path.substr(pos + 1);
    }
    return path;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 1) return 1;

    std::string_view prog = basename_sv(argv[0]);
    if (prog == "corekwas") {
        if (argc < 2) {
            std::fputs("Usage: corekwas <applet> [args...]\nApplets:", stderr);
            for (const auto& a : applets) {
                std::fprintf(stderr, " %.*s", static_cast<int>(a.name.size()), a.name.data());
            }
            std::fputs("\n", stderr);
            return 1;
        }
        prog = argv[1];
        --argc;
        ++argv;
    }

    for (const auto& a : applets) {
        if (a.name == prog) {
            return a.fn(argc, argv);
        }
    }

    std::fprintf(stderr, "corekwas: applet not found: %.*s\n",
                 static_cast<int>(prog.size()), prog.data());
    return 127;
}
