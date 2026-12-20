#include "kvi.hpp"

#include <cstdio>
#include <cstdlib>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace kvi {
namespace {

termios orig_termios{};
bool raw_enabled = false;

} // namespace

void disable_raw_mode() {
    if (raw_enabled) {
        ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
        ::write(STDOUT_FILENO, "\033[?1049l\033[?25h\033[0m", 18);
        raw_enabled = false;
    }
}

void enable_raw_mode() {
    if (::tcgetattr(STDIN_FILENO, &orig_termios) < 0) return;
    if (::write(STDOUT_FILENO, "\033[?1049h", 8) < 0) {}
    std::atexit(disable_raw_mode);

    termios raw = orig_termios;
    raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;

    if (::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
        raw_enabled = true;
    }
}

void update_window_size(EditorState& ed) {
    winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 2) {
        ed.screen_rows = ws.ws_row - 2;
        ed.screen_cols = ws.ws_col;
        return;
    }

    // Fallback для ttyS0: узнаём размер через ANSI-запрос позиции курсора.
    // Применяем только если размер ещё не известен — иначе на ttyS0 это
    // будет висеть по 100 мс на каждый кадр (ttyS0 не отвечает на DSR).
    if (ed.screen_rows == 24 && ed.screen_cols == 80) {
        if (::write(STDOUT_FILENO, "\033[s\033[999;999H\033[6n", 18) == 18) {
            char buf[32]{};
            size_t i = 0;
            while (i < sizeof(buf) - 1) {
                if (::read(STDIN_FILENO, &buf[i], 1) != 1) break;
                if (buf[i] == 'R') break;
                ++i;
            }
            ::write(STDOUT_FILENO, "\033[u", 3);
            int rows = 0, cols = 0;
            if (std::sscanf(buf, "\033[%d;%dR", &rows, &cols) == 2 && rows > 2 && cols > 0) {
                ed.screen_rows = rows - 2;
                ed.screen_cols = cols;
            }
        }
    }
}

int read_key() {
    char c = 0;
    ssize_t n = 0;
    while ((n = ::read(STDIN_FILENO, &c, 1)) != 1) {
        if (n < 0) return KEY_NONE;
    }

    if (c == '\x1b') {
        char seq[3]{};
        if (::read(STDIN_FILENO, &seq[0], 1) != 1) return KEY_ESC;
        if (::read(STDIN_FILENO, &seq[1], 1) != 1) return KEY_ESC;

        if (seq[0] == '[') {
            if (seq[1] >= '0' && seq[1] <= '9') {
                if (::read(STDIN_FILENO, &seq[2], 1) != 1) return KEY_ESC;
                if (seq[2] == '~') {
                    switch (seq[1]) {
                        case '1': case '7': return HOME_KEY;
                        case '3': return DEL_KEY;
                        case '4': case '8': return END_KEY;
                        case '5': return PAGE_UP;
                        case '6': return PAGE_DOWN;
                    }
                }
            } else {
                switch (seq[1]) {
                    case 'A': return ARROW_UP;
                    case 'B': return ARROW_DOWN;
                    case 'C': return ARROW_RIGHT;
                    case 'D': return ARROW_LEFT;
                    case 'H': return HOME_KEY;
                    case 'F': return END_KEY;
                }
            }
        } else if (seq[0] == 'O') {
            switch (seq[1]) {
                case 'H': return HOME_KEY;
                case 'F': return END_KEY;
            }
        }
        return KEY_ESC;
    }

    if (c == 8 || c == 127) return KEY_BACKSPACE;
    return static_cast<unsigned char>(c);
}

} // namespace kvi