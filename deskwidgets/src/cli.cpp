#include "cli.hpp"
#include "core/constancia_db.hpp"
#include "core/constancia_service.hpp"
#include "core/date_util.hpp"
#include "core/pokemon.hpp"
#include "ui/style_css.hpp"

#include <cairo/cairo.h>
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <json-glib/json-glib.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace dw {

void print_help(const char* prog_name) {
    std::cout
        << "Uso: " << prog_name << " [OPCIONES]\n\n"
        << "Suite nativa ultraliviana de widgets de escritorio (Constancia + Pokédex, Pomodoro Studio, Rincón).\n\n"
        << "Opciones:\n"
        << "  --only <lista>                 all | constancia,pomodoro,rincon (default: all)\n"
        << "  --mode <modo>                  desktop | overlay | window (default: desktop)\n"
        << "  --monitor <conector>           Conector Wayland opcional (ej: eDP-1, HDMI-A-1)\n"
        << "  --anchor <esquina>             top-right | top-left | bottom-right | bottom-left (default: top-right)\n"
        << "  --margin-top <px>              Margen vertical (default: 48)\n"
        << "  --constancia-margin-right <px> Margen horizontal Constancia (default: 24)\n"
        << "  --pomodoro-margin-right <px>   Margen horizontal Pomodoro (default: 400)\n"
        << "  --rincon-margin-right <px>     Margen horizontal Rincón (default: 736)\n"
        << "  --db <ruta>                    Ruta SQLite de Constancia o :memory:\n"
        << "  --colorscripts-dir <ruta>      Ruta a pokemon-colorscripts\n"
        << "  --pomodoro-state <ruta>        Ruta state.json de Pomodoro\n"
        << "  --rincon-state <ruta>          Ruta state.json de Rincón\n"
        << "  --eco                          Desactiva animación idle en Rincón (0 FPS en reposo)\n"
        << "  --pokedex                      Imprime resumen de racha y Pokédex en terminal y sale\n"
        << "  --check                        Verifica GTK4, Gtk4LayerShell, CSS, SQLite, json-glib y sprites\n"
        << "  --smoke-exit-ms <ms>           Cierra automáticamente tras N ms (pruebas/benchmarks)\n"
        << "  -h, --help                     Muestra esta ayuda\n";
}

bool parse_cli_args(int argc, char** argv, CliOptions& opts) {
    auto need_val = [&](int& i, const char* flag) -> std::optional<std::string> {
        if (i + 1 >= argc) {
            std::cerr << "Error: falta argumento para " << flag << "\n";
            return std::nullopt;
        }
        return std::string(argv[++i]);
    };

    auto parse_int = [&](int& i, const char* flag, int& out) -> bool {
        auto v = need_val(i, flag);
        if (!v) return false;
        try {
            out = std::stoi(*v);
            return true;
        } catch (...) {
            std::cerr << "Error: valor entero inválido para " << flag << ": " << *v << "\n";
            return false;
        }
    };

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            opts.show_help = true;
            return true;
        } else if (arg == "--eco") {
            opts.eco = true;
        } else if (arg == "--pokedex") {
            opts.pokedex_cli = true;
        } else if (arg == "--check") {
            opts.check_cli = true;
        } else if (arg == "--only") {
            auto v = need_val(i, "--only");
            if (!v) return false;
            if (*v == "all") {
                opts.show_constancia = opts.show_pomodoro = opts.show_rincon = true;
            } else {
                opts.show_constancia = opts.show_pomodoro = opts.show_rincon = false;
                opts.custom_subset = true;
                size_t pos = 0;
                while (pos <= v->size()) {
                    size_t comma = v->find(',', pos);
                    if (comma == std::string::npos) comma = v->size();
                    std::string tok = trim_string(std::string_view(*v).substr(pos, comma - pos));
                    if (tok == "constancia") opts.show_constancia = true;
                    else if (tok == "pomodoro") opts.show_pomodoro = true;
                    else if (tok == "rincon") opts.show_rincon = true;
                    else if (!tok.empty()) {
                        std::cerr << "Error: widget desconocido en --only: " << tok << "\n";
                        return false;
                    }
                    if (comma == v->size()) break;
                    pos = comma + 1;
                }
                if (!opts.show_constancia && !opts.show_pomodoro && !opts.show_rincon) {
                    std::cerr << "Error: --only debe incluir al menos un widget válido.\n";
                    return false;
                }
            }
        } else if (arg == "--mode") {
            auto v = need_val(i, "--mode");
            if (!v) return false;
            if (*v != "desktop" && *v != "overlay" && *v != "window") {
                std::cerr << "Error: --mode inválido: " << *v << "\n";
                return false;
            }
            opts.mode = *v;
        } else if (arg == "--monitor") {
            auto v = need_val(i, "--monitor");
            if (!v) return false;
            opts.monitor = *v;
        } else if (arg == "--anchor") {
            auto v = need_val(i, "--anchor");
            if (!v) return false;
            if (*v != "top-right" && *v != "top-left" && *v != "bottom-right" && *v != "bottom-left") {
                std::cerr << "Error: --anchor inválido: " << *v << "\n";
                return false;
            }
            opts.anchor = *v;
        } else if (arg == "--margin-top") {
            if (!parse_int(i, "--margin-top", opts.margin_top)) return false;
        } else if (arg == "--constancia-margin-right") {
            if (!parse_int(i, "--constancia-margin-right", opts.constancia_margin_right)) return false;
        } else if (arg == "--pomodoro-margin-right") {
            if (!parse_int(i, "--pomodoro-margin-right", opts.pomodoro_margin_right)) return false;
        } else if (arg == "--rincon-margin-right") {
            if (!parse_int(i, "--rincon-margin-right", opts.rincon_margin_right)) return false;
        } else if (arg == "--db") {
            auto v = need_val(i, "--db");
            if (!v) return false;
            opts.db_path = *v;
        } else if (arg == "--colorscripts-dir") {
            auto v = need_val(i, "--colorscripts-dir");
            if (!v) return false;
            opts.colorscripts_dir = *v;
        } else if (arg == "--pomodoro-state") {
            auto v = need_val(i, "--pomodoro-state");
            if (!v) return false;
            opts.pomodoro_state = *v;
        } else if (arg == "--rincon-state") {
            auto v = need_val(i, "--rincon-state");
            if (!v) return false;
            opts.rincon_state = *v;
        } else if (arg == "--smoke-exit-ms") {
            int ms = 0;
            if (!parse_int(i, "--smoke-exit-ms", ms)) return false;
            opts.smoke_exit_ms = ms;
        } else {
            std::cerr << "Error: opción desconocida: " << arg << "\n";
            return false;
        }
    }
    return true;
}

int run_pokedex_cli(const CliOptions& opts) {
    PokemonCatalog catalog(opts.colorscripts_dir);
    ConstanciaDb db(opts.db_path);
    ConstanciaService svc(db, catalog);
    svc.evaluate_streak_unlocks();

    int streak = svc.get_streak();
    auto ms = svc.get_weekly_milestone_status();
    auto stats = svc.get_pokedex_stats();
    auto entries = svc.list_pokedex_entries();

    const char* day_word = (streak == 1) ? "día" : "días";
    const char* next_icon = (ms.next_tier == TIER_LEGENDARY) ? "♛" : "★";
    const char* next_label = tier_label_es(ms.next_tier);

    std::cout << "╔══════════════════════════════════════════╗\n";
    std::cout << "║        CONSTANCIA · POKÉDEX RACHA        ║\n";
    std::cout << "╚══════════════════════════════════════════╝\n";
    std::cout << "Racha actual : 🔥 " << streak << " " << day_word << "\n";
    std::cout << "Meta semanal : Semana " << ms.week_number << " (" << ms.days_into_week << "/7) · "
              << "Día " << ms.next_milestone_day << " -> " << next_icon << " " << next_label << "\n";
    std::cout << "Colección    : " << stats.total_unlocked << " capturados · "
              << "★ " << stats.semi_legendary_count << " Semi-Leg. · "
              << "♛ " << stats.legendary_count << " Leg. · "
              << "✨ " << stats.shiny_count << " Shiny\n";

    if (entries.empty()) {
        std::cout << "\nTodavía no desbloqueaste ningún Pokémon.\n";
        std::cout << "Completá 1 rutina o meta hoy en Constancia para desbloquear tu Día 1.\n";
        return 0;
    }

    const auto& latest = entries.back();
    std::string tier_tag;
    if (latest.tier == TIER_LEGENDARY) tier_tag = " [♛ Legendario]";
    else if (latest.tier == TIER_SEMI_LEGENDARY) tier_tag = " [★ Semi-Legendario]";
    std::string shiny_tag = latest.is_shiny ? " ✨ Shiny" : "";

    char num_buf[16];
    std::snprintf(num_buf, sizeof(num_buf), "#%03d", latest.dex_number);
    std::cout << "\nÚltimo desbloqueo (Día " << latest.streak_day << "): "
              << num_buf << " " << latest.display_name << tier_tag << shiny_tag << "\n";

    if (auto raw = catalog.read_raw_ansi(latest.pokemon_name, latest.is_shiny); raw && !raw->empty()) {
        while (!raw->empty() && raw->back() == '\n') raw->pop_back();
        std::cout << "\n" << *raw << "\n";
    }

    std::cout << "\nEntradas desbloqueadas:\n";
    size_t start_idx = entries.size() > 10 ? entries.size() - 10 : 0;
    for (size_t i = start_idx; i < entries.size(); ++i) {
        const auto& e = entries[i];
        std::string mark;
        if (e.tier == TIER_LEGENDARY) mark = " ♛";
        else if (e.tier == TIER_SEMI_LEGENDARY) mark = " ★";
        if (e.is_shiny) mark += " ✨";

        char line_buf[64];
        std::snprintf(line_buf, sizeof(line_buf), "  Día %2d · #%03d ", e.streak_day, e.dex_number);
        std::cout << line_buf << e.display_name << mark << " (" << e.unlocked_date.to_iso() << ")\n";
    }
    if (entries.size() > 10) {
        std::cout << "  ... y " << (entries.size() - 10) << " entradas anteriores.\n";
    }
    return 0;
}

int run_check_cli(const CliOptions& opts) {
    bool ok = true;

    // 1. GTK4
    gboolean has_display = gtk_init_check();
    std::cout << "[OK] Gtk " << gtk_get_major_version() << "." << gtk_get_minor_version()
              << "." << gtk_get_micro_version()
              << " (display=" << (has_display ? "OK" : "headless")
              << ", GSK_RENDERER=" << (g_getenv("GSK_RENDERER") ? g_getenv("GSK_RENDERER") : "default")
              << ")\n";

    // 2. Gtk4LayerShell
    bool ls_supported = has_display && gtk_layer_is_supported();
    std::cout << "[OK] Gtk4LayerShell " << gtk_layer_get_major_version() << "."
              << gtk_layer_get_minor_version() << "." << gtk_layer_get_micro_version()
              << " (layer_shell_supported=" << (ls_supported ? "true" : "false") << ")\n";

    // 3. CSS parsing
    {
        std::vector<std::string> css_errors;
        GtkCssProvider* prov = gtk_css_provider_new();
        g_signal_connect(prov, "parsing-error", G_CALLBACK(+[](GtkCssProvider*, GtkCssSection*, GError* err, gpointer d) {
            if (err && err->message) {
                static_cast<std::vector<std::string>*>(d)->emplace_back(err->message);
            }
        }), &css_errors);
        gtk_css_provider_load_from_string(prov, UNIFIED_CSS);
        g_object_unref(prov);
        if (!css_errors.empty()) {
            ok = false;
            std::cerr << "[FAIL] CSS: " << css_errors[0] << "\n";
        } else {
            std::cout << "[OK] CSS (embedded unified stylesheet)\n";
        }
    }

    // 4. SQLite
    std::string check_db = opts.db_path.value_or(":memory:");
    try {
        ConstanciaDb db(check_db);
        PokemonCatalog cat(opts.colorscripts_dir);
        ConstanciaService svc(db, cat);
        (void)svc.get_streak();
        (void)svc.get_pokedex_stats();
        std::cout << "[OK] SQLite " << sqlite3_libversion() << " (" << check_db << ")\n";
    } catch (const std::exception& ex) {
        ok = false;
        std::cerr << "[FAIL] SQLite: " << ex.what() << "\n";
    }

    // 5. json-glib
    {
        JsonParser* p = json_parser_new();
        GError* err = nullptr;
        gboolean parsed = json_parser_load_from_data(p, "{\"ok\":true}", -1, &err);
        if (err) g_error_free(err);
        g_object_unref(p);
        if (parsed) {
            std::cout << "[OK] json-glib (" << JSON_MAJOR_VERSION << "." << JSON_MINOR_VERSION
                      << "." << JSON_MICRO_VERSION << ")\n";
        } else {
            ok = false;
            std::cerr << "[FAIL] json-glib\n";
        }
    }

    // 6. pokemon-colorscripts + ANSI sprite decode + Cairo surface
    try {
        PokemonCatalog cat(opts.colorscripts_dir);
        if (cat.using_fallback()) {
            std::cout << "[WARN] pokemon-colorscripts no encontrado (respaldo de "
                      << cat.total_species() << " especies)\n";
        } else {
            const SpriteImage* sp = cat.load_sprite("pikachu", false);
            if (!sp || sp->width <= 0 || sp->height <= 0) {
                throw std::runtime_error("No se pudo decodificar el sprite de pikachu");
            }
            auto buf = sp->to_cairo_argb32();
            int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, sp->width);
            cairo_surface_t* surf = cairo_image_surface_create_for_data(
                buf.data(), CAIRO_FORMAT_ARGB32, sp->width, sp->height, stride
            );
            cairo_status_t status = cairo_surface_status(surf);
            cairo_surface_destroy(surf);
            if (status != CAIRO_STATUS_SUCCESS) {
                throw std::runtime_error("Error creando superficie Cairo");
            }
            std::cout << "[OK] pokemon-colorscripts (" << cat.total_species()
                      << " especies, dir=" << cat.base_dir()->string()
                      << ", sprite_test=" << sp->width << "x" << sp->height << ")\n";
        }
    } catch (const std::exception& ex) {
        ok = false;
        std::cerr << "[FAIL] pokemon-colorscripts: " << ex.what() << "\n";
    }

    return ok ? 0 : 1;
}

} // namespace dw
