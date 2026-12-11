#pragma once

#include <optional>
#include <string>

namespace dw {

struct CliOptions {
    bool show_constancia = true;
    bool show_pomodoro = true;
    bool show_rincon = true;
    bool custom_subset = false;

    std::string mode = "desktop";
    std::optional<std::string> monitor;
    std::string anchor = "top-right";
    int margin_top = 48;
    int constancia_margin_right = 24;
    int pomodoro_margin_right = 400;
    int rincon_margin_right = 736;

    std::optional<std::string> db_path;
    std::optional<std::string> colorscripts_dir;
    std::optional<std::string> pomodoro_state;
    std::optional<std::string> rincon_state;

    bool eco = false;
    bool pokedex_cli = false;
    bool check_cli = false;
    bool show_help = false;
    std::optional<int> smoke_exit_ms;
};

// Parses argv into CliOptions. Returns false on invalid arguments (prints error to stderr).
bool parse_cli_args(int argc, char** argv, CliOptions& opts);
void print_help(const char* prog_name);

int run_pokedex_cli(const CliOptions& opts);
int run_check_cli(const CliOptions& opts);

} // namespace dw
