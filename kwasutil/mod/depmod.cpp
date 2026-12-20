#include "kwasutil.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <elf.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <sys/utsname.h>

namespace fs = std::filesystem;

namespace {

std::string normalize_name(std::string_view s) {
    std::string out(s);
    if (out.ends_with(".ko")) out.resize(out.size() - 3);
    for (char& c : out) {
        if (c == '-') c = '_';
    }
    return out;
}

struct ModMeta {
    std::string rel_path;
    std::vector<std::string> direct_deps;
    std::vector<std::string> aliases;
};

bool parse_ko_modinfo(const fs::path& ko_path, ModMeta& out) {
    std::ifstream f(ko_path, std::ios::binary);
    if (!f) return false;

    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (data.size() < sizeof(Elf64_Ehdr)) return false;

    const auto* ehdr = reinterpret_cast<const Elf64_Ehdr*>(data.data());
    if (std::memcmp(ehdr->e_ident, ELFMAG, SELFMAG) != 0 || ehdr->e_ident[EI_CLASS] != ELFCLASS64) {
        return false;
    }

    if (ehdr->e_shoff == 0 || ehdr->e_shnum == 0 ||
        ehdr->e_shoff + static_cast<size_t>(ehdr->e_shnum) * sizeof(Elf64_Shdr) > data.size()) {
        return false;
    }

    const auto* shdrs = reinterpret_cast<const Elf64_Shdr*>(data.data() + ehdr->e_shoff);
    if (ehdr->e_shstrndx >= ehdr->e_shnum) return false;

    const auto& shstr = shdrs[ehdr->e_shstrndx];
    if (shstr.sh_offset + shstr.sh_size > data.size()) return false;
    const char* strtab = reinterpret_cast<const char*>(data.data() + shstr.sh_offset);

    for (uint16_t i = 0; i < ehdr->e_shnum; ++i) {
        if (shdrs[i].sh_name >= shstr.sh_size) continue;
        std::string_view sec_name(strtab + shdrs[i].sh_name);
        if (sec_name != ".modinfo") continue;

        size_t off = shdrs[i].sh_offset;
        size_t sz = shdrs[i].sh_size;
        if (off + sz > data.size()) return false;

        const char* p = reinterpret_cast<const char*>(data.data() + off);
        size_t pos = 0;
        while (pos < sz) {
            std::string_view entry(p + pos);
            pos += entry.size() + 1;
            if (entry.empty()) continue;

            if (entry.starts_with("alias=")) {
                out.aliases.emplace_back(entry.substr(6));
            } else if (entry.starts_with("depends=")) {
                std::string_view deps_str = entry.substr(8);
                size_t dpos = 0;
                while (dpos < deps_str.size()) {
                    auto comma = deps_str.find(',', dpos);
                    std::string_view dep = (comma == std::string_view::npos)
                                               ? deps_str.substr(dpos)
                                               : deps_str.substr(dpos, comma - dpos);
                    if (!dep.empty()) {
                        out.direct_deps.push_back(normalize_name(dep));
                    }
                    if (comma == std::string_view::npos) break;
                    dpos = comma + 1;
                }
            }
        }
        return true;
    }
    return true;
}

void collect_all_deps(const std::string& mod,
                      const std::unordered_map<std::string, ModMeta>& db,
                      std::unordered_set<std::string>& visited,
                      std::vector<std::string>& ordered_deps) {
    auto it = db.find(mod);
    if (it == db.end()) return;

    for (const auto& dep : it->second.direct_deps) {
        if (visited.insert(dep).second) {
            auto dep_it = db.find(dep);
            if (dep_it != db.end()) {
                ordered_deps.push_back(dep_it->second.rel_path);
                collect_all_deps(dep, db, visited, ordered_deps);
            }
        }
    }
}

} // namespace

int cmd_depmod(int argc, char** argv) {
    std::string base_dir = "/";
    std::string kver;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-b" && i + 1 < argc) {
            base_dir = argv[++i];
        } else if (arg == "-F" && i + 1 < argc) {
            ++i; // Пропускаем System.map для совместимости
        } else if (arg == "-a" || arg == "-A" || arg == "-e" || arg == "-q" || arg == "-v") {
            // Совместимость со стандартными флагами depmod
        } else if (!arg.starts_with("-")) {
            kver = arg;
        }
    }

    if (kver.empty()) {
        utsname uts{};
        if (::uname(&uts) == 0) kver = uts.release;
    }

    fs::path mod_root = fs::path(base_dir) / "lib" / "modules" / kver;
    std::error_code ec;
    if (!fs::exists(mod_root, ec)) {
        std::fprintf(stderr, "depmod: directory '%s' does not exist\n", mod_root.c_str());
        return 1;
    }

    std::unordered_map<std::string, ModMeta> db;
    std::vector<std::string> mod_order;

    for (const auto& entry : fs::recursive_directory_iterator(mod_root, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != ".ko") continue;

        fs::path rel = fs::relative(entry.path(), mod_root, ec);
        std::string norm = normalize_name(entry.path().filename().string());

        ModMeta meta;
        meta.rel_path = rel.generic_string();
        parse_ko_modinfo(entry.path(), meta);

        db[norm] = std::move(meta);
        mod_order.push_back(norm);
    }

    std::sort(mod_order.begin(), mod_order.end());

    std::ofstream dep_out(mod_root / "modules.dep", std::ios::trunc);
    std::ofstream alias_out(mod_root / "modules.alias", std::ios::trunc);
    if (!dep_out || !alias_out) {
        std::fprintf(stderr, "depmod: failed to write index files in '%s'\n", mod_root.c_str());
        return 1;
    }

    alias_out << "# Aliases extracted from modules themselves.\n";

    for (const auto& mod : mod_order) {
        const auto& meta = db[mod];
        std::unordered_set<std::string> visited{mod};
        std::vector<std::string> all_deps;
        collect_all_deps(mod, db, visited, all_deps);

        dep_out << meta.rel_path << ":";
        for (const auto& d : all_deps) {
            dep_out << " " << d;
        }
        dep_out << '\n';

        for (const auto& al : meta.aliases) {
            alias_out << "alias " << al << " " << mod << '\n';
        }
    }

    return 0;
}
