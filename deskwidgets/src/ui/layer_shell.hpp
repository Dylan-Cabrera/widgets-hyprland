#pragma once

#include <gtk/gtk.h>

#include <optional>
#include <string>

namespace dw {

struct LayerShellConfig {
    std::string mode = "desktop"; // "desktop" | "overlay" | "window"
    std::optional<std::string> monitor;
    std::string anchor = "top-right"; // "top-right" | "top-left" | "bottom-right" | "bottom-left"
    int margin_top = 48;
    int margin_right = 24;
    std::string ns = "deskwidgets";
};

bool configure_layer_shell(GtkWindow* window, const LayerShellConfig& cfg);

} // namespace dw
