#include "kvi.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>

namespace kvi {

void render_screen(EditorState& ed) {
    update_window_size(ed);
    clamp_cursor(ed);

    int gutter_w = static_cast<int>(std::to_string(ed.lines.size()).size()) + 1;
    if (gutter_w < 4) gutter_w = 4;
    if (gutter_w > 12) gutter_w = 12;
    int text_cols = std::max(10, ed.screen_cols - gutter_w);

    // Вертикальная и горизонтальная прокрутка
    if (ed.cy < ed.row_off) ed.row_off = ed.cy;
    if (ed.cy >= ed.row_off + static_cast<size_t>(ed.screen_rows)) {
        ed.row_off = ed.cy - static_cast<size_t>(ed.screen_rows) + 1;
    }
    if (ed.cx < ed.col_off) ed.col_off = ed.cx;
    if (ed.cx >= ed.col_off + static_cast<size_t>(text_cols)) {
        ed.col_off = ed.cx - static_cast<size_t>(text_cols) + 1;
    }

    std::string out;
    out.reserve(static_cast<size_t>(ed.screen_rows * ed.screen_cols) + 512);
    out += "\033[?25l\033[H"; // скрыть курсор и перейти в (1,1)

    for (int y = 0; y < ed.screen_rows; ++y) {
        size_t file_row = ed.row_off + static_cast<size_t>(y);
        out += "\033[2K";
        if (file_row < ed.lines.size()) {
            char num[32];
            std::snprintf(num, sizeof(num), "\033[90m%*zu \033[0m", gutter_w - 1, file_row + 1);
            out += num;

            const std::string& line = ed.lines[file_row];
            if (ed.col_off < line.size()) {
                out.append(line, ed.col_off, static_cast<size_t>(text_cols));
            }
        } else {
            out += "\033[34m~\033[0m";
        }
        out += "\r\n";
    }

    // Статус-бар
    const char* mode_str = (ed.mode == Mode::Insert)
                               ? " INSERT "
                               : (ed.mode == Mode::Command ? " COMMAND " : " NORMAL ");
    const char* mode_color = (ed.mode == Mode::Insert)
                                 ? "\033[1;30;42m"
                                 : (ed.mode == Mode::Command ? "\033[1;30;43m" : "\033[1;30;46m");

    std::string fname = ed.filename.empty() ? "[No Name]" : ed.filename;
    if (ed.dirty) fname += " [+]";

    char pos_buf[64];
    std::snprintf(pos_buf, sizeof(pos_buf), " %zu:%zu ", ed.cy + 1, ed.cx + 1);
    std::string pos_str = pos_buf;

    out += "\033[2K";
    out += mode_color;
    out += mode_str;
    out += "\033[0;7m ";
    out += fname;

    int used = static_cast<int>(std::strlen(mode_str) + 1 + fname.size() + pos_str.size());
    if (used < ed.screen_cols) {
        out.append(static_cast<size_t>(ed.screen_cols - used), ' ');
    }
    out += pos_str;
    out += "\033[0m\r\n";

    // Командная / статусная строка в самом низу
    out += "\033[2K";
    if (ed.mode == Mode::Command) {
        out += ed.cmd_buf;
    } else {
        out += ed.status_msg;
    }

    // Позиционирование курсора
    if (ed.mode == Mode::Command) {
        int col = static_cast<int>(ed.cmd_buf.size()) + 1;
        char cur[32];
        std::snprintf(cur, sizeof(cur), "\033[%d;%dH", ed.screen_rows + 2, col);
        out += cur;
    } else {
        int row = static_cast<int>(ed.cy - ed.row_off) + 1;
        int col = gutter_w + static_cast<int>(ed.cx - ed.col_off) + 1;
        char cur[32];
        std::snprintf(cur, sizeof(cur), "\033[%d;%dH", row, col);
        out += cur;
    }

    out += "\033[?25h"; // показать курсор
    ::write(STDOUT_FILENO, out.data(), out.size());
}

} // namespace kvi

