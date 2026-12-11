#include "cli.hpp"
#include "core/pomodoro_state.hpp"
#include "core/rincon_state.hpp"
#include "ui/constancia_window.hpp"
#include "ui/pomodoro_window.hpp"
#include "ui/rincon_window.hpp"
#include "ui/style_css.hpp"

#include <gtk/gtk.h>

#include <memory>

namespace {

struct AppContext {
    dw::CliOptions opts;
    std::unique_ptr<dw::ConstanciaWindow> constancia;
    std::unique_ptr<dw::PomodoroWindow> pomodoro;
    std::unique_ptr<dw::RinconWindow> rincon;
    bool activated = false;
};

void on_activate(GtkApplication* app, gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    if (ctx->activated) {
        // Already running in single-instance mode; re-present windows if activated again.
        if (ctx->constancia) gtk_window_present(ctx->constancia->widget());
        if (ctx->pomodoro) gtk_window_present(ctx->pomodoro->widget());
        if (ctx->rincon) gtk_window_present(ctx->rincon->widget());
        return;
    }
    ctx->activated = true;

    // Load unified CSS once for the entire display
    GtkCssProvider* provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, dw::UNIFIED_CSS);
    if (GdkDisplay* display = gdk_display_get_default(); display != nullptr) {
        gtk_style_context_add_provider_for_display(
            display,
            GTK_STYLE_PROVIDER(provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }
    g_object_unref(provider);

    if (ctx->opts.show_constancia) {
        dw::LayerShellConfig cfg;
        cfg.mode = ctx->opts.mode;
        cfg.monitor = ctx->opts.monitor;
        cfg.anchor = ctx->opts.anchor;
        cfg.margin_top = ctx->opts.margin_top;
        cfg.margin_right = ctx->opts.constancia_margin_right;
        cfg.ns = "constancia";
        ctx->constancia = std::make_unique<dw::ConstanciaWindow>(
            app, cfg, ctx->opts.db_path, ctx->opts.colorscripts_dir
        );
    }

    if (ctx->opts.show_pomodoro) {
        dw::LayerShellConfig cfg;
        cfg.mode = ctx->opts.mode;
        cfg.monitor = ctx->opts.monitor;
        cfg.anchor = ctx->opts.anchor;
        cfg.margin_top = ctx->opts.margin_top;
        cfg.margin_right = ctx->opts.pomodoro_margin_right;
        cfg.ns = "pomodoro-widget";
        ctx->pomodoro = std::make_unique<dw::PomodoroWindow>(
            app, cfg, dw::resolve_pomodoro_state_path(ctx->opts.pomodoro_state)
        );
    }

    if (ctx->opts.show_rincon) {
        dw::LayerShellConfig cfg;
        cfg.mode = ctx->opts.mode;
        cfg.monitor = ctx->opts.monitor;
        cfg.anchor = ctx->opts.anchor;
        cfg.margin_top = ctx->opts.margin_top;
        cfg.margin_right = ctx->opts.rincon_margin_right;
        cfg.ns = "rincon-widget";
        ctx->rincon = std::make_unique<dw::RinconWindow>(
            app, cfg, dw::resolve_rincon_state_path(ctx->opts.rincon_state), ctx->opts.eco
        );
    }

    if (ctx->opts.smoke_exit_ms.has_value()) {
        int ms = *ctx->opts.smoke_exit_ms;
        if (ms < 50) ms = 50;
        g_timeout_add(static_cast<guint>(ms), +[](gpointer a) -> gboolean {
            g_application_quit(G_APPLICATION(a));
            return G_SOURCE_REMOVE;
        }, app);
    }
}

void on_shutdown(GtkApplication*, gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    ctx->rincon.reset();
    ctx->pomodoro.reset();
    ctx->constancia.reset();
}

} // namespace

int main(int argc, char** argv) {
    // Default to Cairo renderer and disable Vulkan/GL init to avoid GPU driver
    // RSS/swap bloat while still respecting explicit user env var overrides.
    g_setenv("GSK_RENDERER", "cairo", FALSE);
    g_setenv("GDK_DISABLE", "vulkan,gl", FALSE);

    dw::CliOptions opts;
    if (!dw::parse_cli_args(argc, argv, opts)) {
        return 2;
    }
    if (opts.show_help) {
        dw::print_help(argv[0]);
        return 0;
    }
    if (opts.pokedex_cli) {
        return dw::run_pokedex_cli(opts);
    }
    if (opts.check_cli) {
        return dw::run_check_cli(opts);
    }

    bool non_unique = opts.smoke_exit_ms.has_value() ||
                      opts.custom_subset ||
                      opts.db_path.has_value() ||
                      opts.pomodoro_state.has_value() ||
                      opts.rincon_state.has_value() ||
                      opts.mode == "window";

    GApplicationFlags flags = non_unique ? G_APPLICATION_NON_UNIQUE : G_APPLICATION_DEFAULT_FLAGS;
    GtkApplication* app = gtk_application_new("dev.dylan.DeskWidgets", flags);

    AppContext ctx;
    ctx.opts = std::move(opts);

    g_signal_connect(app, "activate", G_CALLBACK(&on_activate), &ctx);
    g_signal_connect(app, "shutdown", G_CALLBACK(&on_shutdown), &ctx);

    // Pass empty argv to GtkApplication since we already parsed all CLI options.
    int status = g_application_run(G_APPLICATION(app), 0, nullptr);
    g_object_unref(app);
    return status;
}
