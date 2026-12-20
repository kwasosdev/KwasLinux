#include "kvi.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>

namespace kvi {

void load_file(EditorState& ed, const std::string& path) {
    ed.filename = path;
    std::ifstream f(path);
    if (!f) {
        ed.lines = {""};
        ed.status_msg = "\"" + path + "\" [New File]";
        return;
    }

    ed.lines.clear();
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ed.lines.push_back(std::move(line));
    }
    if (ed.lines.empty()) ed.lines.push_back("");
    ed.dirty = false;
    ed.status_msg = "\"" + path + "\" " + std::to_string(ed.lines.size()) + "L";
}

bool save_file(EditorState& ed) {
    if (ed.filename.empty()) {
        ed.status_msg = "E32: No file name (use :w <filename>)";
        return false;
    }
    std::ofstream f(ed.filename, std::ios::trunc);
    if (!f) {
        ed.status_msg = "E212: Can't open file for writing: " + std::string(std::strerror(errno));
        return false;
    }

    size_t bytes = 0;
    for (size_t i = 0; i < ed.lines.size(); ++i) {
        f << ed.lines[i];
        bytes += ed.lines[i].size();
        if (i + 1 < ed.lines.size() || !ed.lines[i].empty()) {
            f << '\n';
            ++bytes;
        }
    }
    f.flush();
    ed.dirty = false;
    ed.status_msg = "\"" + ed.filename + "\" " + std::to_string(ed.lines.size()) + "L, " +
                    std::to_string(bytes) + "B written";
    return true;
}

void clamp_cursor(EditorState& ed) {
    if (ed.lines.empty()) ed.lines.push_back("");
    if (ed.cy >= ed.lines.size()) ed.cy = ed.lines.size() - 1;

    size_t len = ed.lines[ed.cy].size();
    if (ed.mode == Mode::Normal) {
        size_t max_cx = (len > 0) ? len - 1 : 0;
        if (ed.cx > max_cx) ed.cx = max_cx;
    } else {
        if (ed.cx > len) ed.cx = len;
    }
}

void insert_char(EditorState& ed, char c) {
    clamp_cursor(ed);
    ed.lines[ed.cy].insert(ed.cx, 1, c);
    ++ed.cx;
    ed.dirty = true;
}

void insert_newline(EditorState& ed) {
    clamp_cursor(ed);
    std::string& cur = ed.lines[ed.cy];
    std::string tail = cur.substr(ed.cx);
    cur.erase(ed.cx);
    ed.lines.insert(ed.lines.begin() + static_cast<long>(ed.cy + 1), std::move(tail));
    ++ed.cy;
    ed.cx = 0;
    ed.dirty = true;
}

void delete_char_before(EditorState& ed) {
    clamp_cursor(ed);
    if (ed.cx > 0) {
        ed.lines[ed.cy].erase(ed.cx - 1, 1);
        --ed.cx;
        ed.dirty = true;
    } else if (ed.cy > 0) {
        size_t prev_len = ed.lines[ed.cy - 1].size();
        ed.lines[ed.cy - 1] += ed.lines[ed.cy];
        ed.lines.erase(ed.lines.begin() + static_cast<long>(ed.cy));
        --ed.cy;
        ed.cx = prev_len;
        ed.dirty = true;
    }
}

void delete_char_at(EditorState& ed) {
    clamp_cursor(ed);
    std::string& cur = ed.lines[ed.cy];
    if (ed.cx < cur.size()) {
        cur.erase(ed.cx, 1);
        ed.dirty = true;
        clamp_cursor(ed);
    } else if (ed.cy + 1 < ed.lines.size()) {
        cur += ed.lines[ed.cy + 1];
        ed.lines.erase(ed.lines.begin() + static_cast<long>(ed.cy + 1));
        ed.dirty = true;
    }
}

void delete_line(EditorState& ed) {
    ed.yank_buf = ed.lines[ed.cy];
    if (ed.lines.size() > 1) {
        ed.lines.erase(ed.lines.begin() + static_cast<long>(ed.cy));
    } else {
        ed.lines[0].clear();
    }
    ed.dirty = true;
    clamp_cursor(ed);
}

void find_next(EditorState& ed) {
    if (ed.search_query.empty()) return;
    size_t total = ed.lines.size();
    for (size_t step = 0; step <= total; ++step) {
        size_t row = (ed.cy + step) % total;
        size_t start_col = (step == 0) ? ed.cx + 1 : 0;
        if (start_col <= ed.lines[row].size()) {
            size_t pos = ed.lines[row].find(ed.search_query, start_col);
            if (pos != std::string::npos) {
                ed.cy = row;
                ed.cx = pos;
                ed.status_msg = "/" + ed.search_query;
                return;
            }
        }
    }
    ed.status_msg = "Pattern not found: " + ed.search_query;
}

} // namespace kvi

