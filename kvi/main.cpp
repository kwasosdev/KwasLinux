#include "kvi.hpp"

#include <cctype>
#include <cstdlib>
#include <string>

namespace kvi {
namespace {

void execute_command(EditorState& ed) {
    if (ed.cmd_buf.empty()) return;
    char prefix = ed.cmd_buf[0];
    std::string arg = ed.cmd_buf.substr(1);

    if (prefix == '/') {
        ed.search_query = arg;
        find_next(ed);
        return;
    }

    if (arg.empty()) return;

    if (arg == "q") {
        if (ed.dirty) {
            ed.status_msg = "E37: No write since last change (add ! to override)";
        } else {
            ed.quit = true;
        }
    } else if (arg == "q!") {
        ed.quit = true;
    } else if (arg == "w") {
        save_file(ed);
    } else if (arg.starts_with("w ")) {
        ed.filename = arg.substr(2);
        save_file(ed);
    } else if (arg == "wq" || arg == "x") {
        if (save_file(ed)) ed.quit = true;
    } else if (arg == "wq!") {
        save_file(ed);
        ed.quit = true;
    } else if (std::isdigit(static_cast<unsigned char>(arg[0]))) {
        size_t target = static_cast<size_t>(std::strtoull(arg.c_str(), nullptr, 10));
        if (target > 0) {
            ed.cy = (target <= ed.lines.size()) ? target - 1 : ed.lines.size() - 1;
            ed.cx = 0;
        }
    } else {
        ed.status_msg = "E492: Not an editor command: " + arg;
    }
}

void process_normal_key(EditorState& ed, int k) {
    if (ed.pending_op != 0) {
        char op = ed.pending_op;
        ed.pending_op = 0;
        if (op == 'd' && k == 'd') {
            delete_line(ed);
            return;
        }
        if (op == 'y' && k == 'y') {
            ed.yank_buf = ed.lines[ed.cy];
            ed.status_msg = "1 line yanked";
            return;
        }
        if (op == 'g' && k == 'g') {
            ed.cy = 0;
            ed.cx = 0;
            return;
        }
    }

    switch (k) {
        case 'h': case ARROW_LEFT:
            if (ed.cx > 0) --ed.cx;
            break;
        case 'l': case ARROW_RIGHT:
            ++ed.cx;
            break;
        case 'k': case ARROW_UP:
            if (ed.cy > 0) --ed.cy;
            break;
        case 'j': case ARROW_DOWN:
            if (ed.cy + 1 < ed.lines.size()) ++ed.cy;
            break;
        case '0': case '^': case HOME_KEY:
            ed.cx = 0;
            break;
        case '$': case END_KEY:
            ed.cx = ed.lines[ed.cy].size();
            break;
        case PAGE_UP:
            ed.cy = (ed.cy > static_cast<size_t>(ed.screen_rows))
                        ? ed.cy - static_cast<size_t>(ed.screen_rows)
                        : 0;
            break;
        case PAGE_DOWN:
            ed.cy = std::min(ed.lines.size() - 1, ed.cy + static_cast<size_t>(ed.screen_rows));
            break;
        case 'G':
            ed.cy = ed.lines.size() - 1;
            ed.cx = 0;
            break;
        case 'g': case 'd': case 'y':
            ed.pending_op = static_cast<char>(k);
            break;
        case 'p':
            if (!ed.yank_buf.empty()) {
                ed.lines.insert(ed.lines.begin() + static_cast<long>(ed.cy + 1), ed.yank_buf);
                ++ed.cy;
                ed.cx = 0;
                ed.dirty = true;
            }
            break;
        case 'x': case DEL_KEY:
            delete_char_at(ed);
            break;
        case 'i':
            ed.mode = Mode::Insert;
            ed.status_msg.clear();
            break;
        case 'a':
            if (!ed.lines[ed.cy].empty()) ++ed.cx;
            ed.mode = Mode::Insert;
            ed.status_msg.clear();
            break;
        case 'A':
            ed.cx = ed.lines[ed.cy].size();
            ed.mode = Mode::Insert;
            ed.status_msg.clear();
            break;
        case 'o':
            ed.lines.insert(ed.lines.begin() + static_cast<long>(ed.cy + 1), "");
            ++ed.cy;
            ed.cx = 0;
            ed.dirty = true;
            ed.mode = Mode::Insert;
            ed.status_msg.clear();
            break;
        case 'O':
            ed.lines.insert(ed.lines.begin() + static_cast<long>(ed.cy), "");
            ed.cx = 0;
            ed.dirty = true;
            ed.mode = Mode::Insert;
            ed.status_msg.clear();
            break;
        case 'n':
            find_next(ed);
            break;
        case ':': case '/':
            ed.mode = Mode::Command;
            ed.cmd_buf = std::string(1, static_cast<char>(k));
            ed.status_msg.clear();
            break;
        default:
            break;
    }
}

void process_insert_key(EditorState& ed, int k) {
    switch (k) {
        case KEY_ESC:
            ed.mode = Mode::Normal;
            if (ed.cx > 0) --ed.cx;
            break;
        case ARROW_LEFT:
            if (ed.cx > 0) --ed.cx;
            break;
        case ARROW_RIGHT:
            if (ed.cx < ed.lines[ed.cy].size()) ++ed.cx;
            break;
        case ARROW_UP:
            if (ed.cy > 0) --ed.cy;
            break;
        case ARROW_DOWN:
            if (ed.cy + 1 < ed.lines.size()) ++ed.cy;
            break;
        case HOME_KEY:
            ed.cx = 0;
            break;
        case END_KEY:
            ed.cx = ed.lines[ed.cy].size();
            break;
        case KEY_ENTER:
            insert_newline(ed);
            break;
        case KEY_BACKSPACE:
            delete_char_before(ed);
            break;
        case DEL_KEY:
            delete_char_at(ed);
            break;
        case '\t':
            for (int i = 0; i < 4; ++i) insert_char(ed, ' ');
            break;
        default:
            if (k >= 32 && k <= 126) {
                insert_char(ed, static_cast<char>(k));
            }
            break;
    }
}

void process_command_key(EditorState& ed, int k) {
    if (k == KEY_ESC) {
        ed.mode = Mode::Normal;
        ed.cmd_buf.clear();
        return;
    }
    if (k == KEY_ENTER) {
        execute_command(ed);
        ed.mode = Mode::Normal;
        ed.cmd_buf.clear();
        return;
    }
    if (k == KEY_BACKSPACE) {
        if (ed.cmd_buf.size() > 1) {
            ed.cmd_buf.pop_back();
        } else {
            ed.mode = Mode::Normal;
            ed.cmd_buf.clear();
        }
        return;
    }
    if (k >= 32 && k <= 126) {
        ed.cmd_buf.push_back(static_cast<char>(k));
    }
}

} // namespace
} // namespace kvi

int main(int argc, char** argv) {
    kvi::EditorState ed;
    if (argc > 1) {
        kvi::load_file(ed, argv[1]);
    } else {
        ed.status_msg = "Kvi 0.1 -- :q to quit, i to insert, :w to save";
    }

    kvi::enable_raw_mode();

    while (!ed.quit) {
        kvi::render_screen(ed);
        int k = kvi::read_key();
        if (k == kvi::KEY_NONE) continue;

        switch (ed.mode) {
            case kvi::Mode::Normal:
                kvi::process_normal_key(ed, k);
                break;
            case kvi::Mode::Insert:
                kvi::process_insert_key(ed, k);
                break;
            case kvi::Mode::Command:
                kvi::process_command_key(ed, k);
                break;
        }
    }

    kvi::disable_raw_mode();
    return 0;
}

