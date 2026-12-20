#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ksh {

struct Redirect {
    int src_fd = 1;          // 0 (stdin), 1 (stdout), 2 (stderr), -1 (&> both)
    std::string target;      // имя файла или "&1" / "&2"
    bool append = false;
    bool is_heredoc = false;
    std::string heredoc_body;
};

struct Command {
    std::vector<std::string> assignments; // VAR=val перед командой
    std::vector<std::string> args;
    std::vector<Redirect> redirs;
};

struct Pipeline {
    std::vector<Command> commands;
    bool negate = false;     // ! cmd
    bool background = false; // cmd &
};

struct ShellOptions {
    bool errexit = false;    // set -e
    bool nounset = false;    // set -u
    bool xtrace = false;     // set -x
    bool pipefail = false;   // set -o pipefail
};

// Глобальное состояние оболочки
extern int last_status;
extern std::string script_name;
extern std::vector<std::string> positional_args;
extern ShellOptions shell_opts;
extern std::unordered_map<std::string, std::vector<std::string>> shell_arrays;

// Редактор строки и история (line_editor.cpp)
void load_history();
void save_history();
void clear_history();
const std::vector<std::string>& get_history();
bool read_line_interactive(std::string& out_line);

// Парсер и раскрытие переменных (parser.cpp)
std::string expand_word(std::string_view word, bool is_single_quoted = false);
std::vector<std::string> expand_word_list(std::string_view word);
std::vector<std::string> tokenize(std::string_view line);
std::vector<Command> parse_pipeline(const std::vector<std::string>& tokens);

// Встроенные команды (builtins.cpp)
bool is_builtin(std::string_view cmd) noexcept;
int run_builtin(const Command& cmd);

// Выполнение команд, скриптов и блоков (executor.cpp)
void execute_line(std::string_view line);
void execute_script_text(std::string_view script);
void source_file(const std::filesystem::path& path);
std::string capture_command_output(std::string_view cmd);

} // namespace ksh
