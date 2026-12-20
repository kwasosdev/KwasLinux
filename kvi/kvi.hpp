#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace kvi {

enum class Mode {
    Normal,
    Insert,
    Command
};

enum Key : int {
    KEY_NONE = 0,
    KEY_ESC = 27,
    KEY_ENTER = 13,
    KEY_BACKSPACE = 127,
    ARROW_LEFT = 1000,
    ARROW_RIGHT,
    ARROW_UP,
    ARROW_DOWN,
    DEL_KEY,
    HOME_KEY,
    END_KEY,
    PAGE_UP,
    PAGE_DOWN
};

struct EditorState {
    Mode mode = Mode::Normal;
    std::vector<std::string> lines{""};
    std::string filename;
    std::string status_msg;
    std::string cmd_buf;
    std::string search_query;
    std::string yank_buf;

    size_t cx = 0;       // столбец в текущей строке
    size_t cy = 0;       // номер строки в файле
    size_t row_off = 0;  // смещение вертикальной прокрутки
    size_t col_off = 0;  // смещение горизонтальной прокрутки

    int screen_rows = 24;
    int screen_cols = 80;
    bool dirty = false;
    bool quit = false;
    char pending_op = 0; // для двухсимвольных команд (dd, yy, gg)
};

// terminal.cpp
void enable_raw_mode();
void disable_raw_mode();
void update_window_size(EditorState& ed);
int read_key();

// buffer.cpp
void load_file(EditorState& ed, const std::string& path);
bool save_file(EditorState& ed);
void clamp_cursor(EditorState& ed);
void insert_char(EditorState& ed, char c);
void insert_newline(EditorState& ed);
void delete_char_before(EditorState& ed);
void delete_char_at(EditorState& ed);
void delete_line(EditorState& ed);
void find_next(EditorState& ed);

// render.cpp
void render_screen(EditorState& ed);

} // namespace kvi

