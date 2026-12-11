#include "layer_shell.hpp"

#include <gtk4-layer-shell/gtk4-layer-shell.h>

namespace dw {

bool configure_layer_shell(GtkWindow* window, const LayerShellConfig& cfg) {
    if (cfg.mode == "window") {
        return false;
    }
    if (!gtk_layer_is_supported()) {
        return false;
    }

    gtk_layer_init_for_window(window);
    gtk_layer_set_namespace(window, cfg.ns.c_str());
    gtk_layer_set_layer(
        window,
        cfg.mode == "overlay" ? GTK_LAYER_SHELL_LAYER_OVERLAY : GTK_LAYER_SHELL_LAYER_BOTTOM
    );
    gtk_layer_set_exclusive_zone(window, 0);
    gtk_layer_set_keyboard_mode(window, GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);

    const bool top = cfg.anchor.find("top") != std::string::npos;
    const bool bottom = cfg.anchor.find("bottom") != std::string::npos;
    const bool left = cfg.anchor.find("left") != std::string::npos;
    const bool right = cfg.anchor.find("right") != std::string::npos;

    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_TOP, top);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_BOTTOM, bottom);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_LEFT, left);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_RIGHT, right);

    if (top) gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_TOP, cfg.margin_top);
    if (bottom) gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_BOTTOM, cfg.margin_top);
    if (right) gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_RIGHT, cfg.margin_right);
    if (left) gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_LEFT, cfg.margin_right);

    if (cfg.monitor.has_value() && !cfg.monitor->empty()) {
        GdkDisplay* display = gdk_display_get_default();
        if (display) {
            GListModel* mons = gdk_display_get_monitors(display);
            guint n = g_list_model_get_n_items(mons);
            for (guint i = 0; i < n; ++i) {
                GdkMonitor* m = GDK_MONITOR(g_list_model_get_item(mons, i));
                if (m) {
                    const char* conn = gdk_monitor_get_connector(m);
                    if (conn && *cfg.monitor == conn) {
                        gtk_layer_set_monitor(window, m);
                        g_object_unref(m);
                        break;
                    }
                    g_object_unref(m);
                }
            }
        }
    }

    return true;
}

} // namespace dw
