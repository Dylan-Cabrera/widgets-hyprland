#pragma once

#include "core/pokemon.hpp"

#include <gtk/gtk.h>

#include <array>
#include <string>

namespace dw {

// Creates a GtkDrawingArea configured for crisp nearest-neighbor Pokémon sprites.
// All Cairo surface / pixel buffer memory is owned by the GtkDrawingArea and freed
// automatically on widget destruction.
GtkWidget* sprite_widget_new(int size = 48);

void sprite_widget_set(
    GtkWidget* widget,
    const SpriteImage* sprite,
    bool silhouette = false,
    std::array<uint8_t, 3> silhouette_rgb = {78, 92, 122},
    const std::string& placeholder = "?"
);

} // namespace dw
