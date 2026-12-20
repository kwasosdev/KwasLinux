#include "kwasutil.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <fcntl.h>
#include <fnmatch.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/utsname.h>

namespace fs = std::filesystem;

namespace {

std::string normalize_modname(std::string_view name) {
    std::string out(name);
    if (out.ends_with(".ko")) {
        out.resize(out.size() - 3);
    }
    for (char& c : out) {
        if (c == '-') c = '_';
    }
    return out;
}

std::string extract_modname_from_path(const std::string& path) {
    fs::path p(path);
    return normalize_modname(p.filename().string());
}

std::string get_modules_dir() {
    utsname uts{};
    if (::uname(&uts) == 0) {
        return std::string("/lib/modules/") + uts.release;
    }
    return "/lib/modules";
}

bool is_module_loaded(const std::string& raw_name) {
    std::string target = normalize_modname(raw_name);
    std::ifstream f("/proc/modules");
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        auto sp = line.find(' ');
        std::string loaded = (sp == std::string::npos) ? line : line.substr(0, sp);
        if (normalize_modname(loaded) == target) {
            return true;
        }
    }
    return false;
}

int load_ko_file(const std::string& path, const std::string& params, bool quiet) {
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        if (!quiet) {
            std::fprintf(stderr, "insmod: can't open '%s': %s\n", path.c_str(), std::strerror(errno));
        }
        return 1;
    }

    long ret = ::syscall(SYS_finit_module, fd, params.c_str(), 0);
    int err = errno;
    ::close(fd);

    if (ret < 0) {
        if (err == EEXIST) {
            return 0; // Модуль уже загружен
        }
        if (!quiet) {
            std::fprintf(stderr, "insmod: can't insert '%s': %s\n", path.c_str(), std::strerror(err));
        }
        return 1;
    }
    return 0;
}

struct ModDepDB {
    std::string base_dir;
    // modname -> relative path (e.g. "kernel/drivers/gpu/drm/amd/amdgpu/amdgpu.ko")
    std::unordered_map<std::string, std::string> paths;
    // modname -> list of dependency modnames (in load order: deepest first)
    std::unordered_map<std::string, std::vector<std::string>> deps;
};

ModDepDB load_modules_dep(const std::string& mod_dir) {
    ModDepDB db;
    db.base_dir = mod_dir;

    std::ifstream f(mod_dir + "/modules.dep");
    if (!f) return db;

    std::string line;
    while (std::getline(f, line)) {
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;

        std::string mod_rel = line.substr(0, colon);
        while (!mod_rel.empty() && (mod_rel.back() == ' ' || mod_rel.back() == '\t')) {
            mod_rel.pop_back();
        }
        std::string mod_name = extract_modname_from_path(mod_rel);
        db.paths[mod_name] = mod_rel;

        std::istringstream iss(line.substr(colon + 1));
        std::string dep_rel;
        std::vector<std::string> dep_list;
        while (iss >> dep_rel) {
            std::string dep_name = extract_modname_from_path(dep_rel);
            if (!db.paths.count(dep_name)) {
                db.paths[dep_name] = dep_rel;
            }
            dep_list.push_back(std::move(dep_name));
        }
        // В modules.dep зависимости идут от прямых к глубоким, поэтому переворачиваем для загрузки
        std::reverse(dep_list.begin(), dep_list.end());
        db.deps[mod_name] = std::move(dep_list);
    }
    return db;
}

std::vector<std::string> resolve_aliases(const std::string& mod_dir, const std::string& query) {
    std::vector<std::string> matches;
    std::ifstream f(mod_dir + "/modules.alias");
    if (!f) return matches;

    std::string line;
    while (std::getline(f, line)) {
        if (!line.starts_with("alias ")) continue;
        std::istringstream iss(line);
        std::string kw, pattern, modname;
        if (!(iss >> kw >> pattern >> modname)) continue;

        if (::fnmatch(pattern.c_str(), query.c_str(), 0) == 0) {
            std::string norm = normalize_modname(modname);
            if (std::find(matches.begin(), matches.end(), norm) == matches.end()) {
                matches.push_back(std::move(norm));
            }
        }
    }
    return matches;
}

bool modprobe_load_recursive(const ModDepDB& db,
                             const std::string& raw_target,
                             const std::string& params,
                             std::unordered_set<std::string>& visited,
                             bool quiet) {
    std::string mod = normalize_modname(raw_target);
    if (visited.count(mod) || is_module_loaded(mod)) {
        return true;
    }
    visited.insert(mod);

    auto path_it = db.paths.find(mod);
    if (path_it == db.paths.end()) {
        if (!quiet) {
            std::fprintf(stderr, "modprobe: module %s not found in modules.dep\n", raw_target.c_str());
        }
        return false;
    }

    auto dep_it = db.deps.find(mod);
    if (dep_it != db.deps.end()) {
        for (const auto& dep : dep_it->second) {
            if (!modprobe_load_recursive(db, dep, "", visited, quiet)) {
                return false;
            }
        }
    }

    std::string full_path = path_it->second.starts_with("/")
                                ? path_it->second
                                : (db.base_dir + "/" + path_it->second);
    return load_ko_file(full_path, params, quiet) == 0;
}

} // namespace

int cmd_lsmod(int, char**) {
    std::ifstream f("/proc/modules");
    if (!f) {
        std::perror("lsmod: /proc/modules");
        return 1;
    }

    std::printf("%-24s %10s  %s\n", "Module", "Size", "Used by");
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream iss(line);
        std::string name, size, instances, deps;
        if (iss >> name >> size >> instances) {
            iss >> deps;
            if (deps == "-") deps.clear();
            if (!deps.empty() && deps.back() == ',') deps.pop_back();
            std::printf("%-24s %10s  %s %s\n", name.c_str(), size.c_str(), instances.c_str(), deps.c_str());
        }
    }
    return 0;
}

int cmd_insmod(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: insmod <module.ko> [args...]\n");
        return 1;
    }

    std::string path = argv[1];
    std::string params;
    for (int i = 2; i < argc; ++i) {
        if (!params.empty()) params += ' ';
        params += argv[i];
    }

    return load_ko_file(path, params, false);
}

int cmd_rmmod(int argc, char** argv) {
    bool force = false;
    std::vector<std::string> targets;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-f" || arg == "--force") {
            force = true;
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "Usage: rmmod [-f] <module...>\n");
            return 1;
        } else {
            targets.emplace_back(arg);
        }
    }

    if (targets.empty()) {
        std::fprintf(stderr, "Usage: rmmod [-f] <module...>\n");
        return 1;
    }

    int flags = O_NONBLOCK | (force ? O_TRUNC : 0);
    int rc = 0;
    for (const auto& t : targets) {
        std::string mod = normalize_modname(t);
        if (::syscall(SYS_delete_module, mod.c_str(), flags) < 0) {
            std::fprintf(stderr, "rmmod: can't unload '%s': %s\n", t.c_str(), std::strerror(errno));
            rc = 1;
        }
    }
    return rc;
}

int cmd_modprobe(int argc, char** argv) {
    bool remove_mode = false;
    bool quiet = false;
    bool all_mode = false;
    std::vector<std::string> positional;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-r" || arg == "--remove") {
            remove_mode = true;
        } else if (arg == "-q" || arg == "--quiet") {
            quiet = true;
        } else if (arg == "-a" || arg == "--all") {
            all_mode = true;
        } else if (arg == "-b" || arg == "--use-blacklist") {
            // Принимаем для совместимости со скриптами
        } else if (arg.starts_with("-")) {
            std::fprintf(stderr, "Usage: modprobe [-r] [-q] [-a] <module|modalias> [params...]\n");
            return 1;
        } else {
            positional.emplace_back(arg);
        }
    }

    if (positional.empty()) {
        std::fprintf(stderr, "Usage: modprobe [-r] [-q] [-a] <module|modalias> [params...]\n");
        return 1;
    }

    std::string mod_dir = get_modules_dir();
    ModDepDB db = load_modules_dep(mod_dir);
    if (db.paths.empty()) {
        if (!quiet) {
            std::fprintf(stderr, "modprobe: can't read %s/modules.dep\n", mod_dir.c_str());
        }
        return 1;
    }

    if (remove_mode) {
        int rc = 0;
        for (const auto& t : positional) {
            std::string mod = normalize_modname(t);
            if (::syscall(SYS_delete_module, mod.c_str(), O_NONBLOCK) < 0 && errno != ENOENT) {
                if (!quiet) {
                    std::fprintf(stderr, "modprobe: can't unload '%s': %s\n", t.c_str(), std::strerror(errno));
                }
                rc = 1;
            }
        }
        return rc;
    }

    std::vector<std::string> targets;
    std::string params;

    if (all_mode) {
        targets = positional;
    } else {
        targets.push_back(positional[0]);
        for (size_t i = 1; i < positional.size(); ++i) {
            if (!params.empty()) params += ' ';
            params += positional[i];
        }
    }

    int rc = 0;
    std::unordered_set<std::string> visited;

    for (const auto& t : targets) {
        std::string norm = normalize_modname(t);
        if (db.paths.count(norm)) {
            if (!modprobe_load_recursive(db, norm, params, visited, quiet)) {
                rc = 1;
            }
            continue;
        }

        // Если это не прямое имя модуля, ищем по modalias в modules.alias
        auto aliased = resolve_aliases(mod_dir, t);
        if (aliased.empty()) {
            if (!quiet) {
                std::fprintf(stderr, "modprobe: module %s not found\n", t.c_str());
            }
            rc = 1;
            continue;
        }

        for (const auto& m : aliased) {
            if (!modprobe_load_recursive(db, m, params, visited, quiet)) {
                rc = 1;
            }
        }
    }

    return rc;
}
