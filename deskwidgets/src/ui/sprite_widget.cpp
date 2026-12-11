#include "sprite_widget.hpp"

#include <cairo/cairo.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace dw {

namespace {

struct SpriteState {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixel_buf;
    cairo_surface_t* surface = nullptr;
    std::string placeholder = "?";

    void clear_surface() {
        if (surface) {
            cairo_surface_destroy(surface);
            surface = nullptr;
        }
        pixel_buf.clear();
        width = 0;
        height = 0;
    }

    ~SpriteState() {
        clear_surface();
    }
};

constexpr const char* kSpriteStateKey = "dw-sprite-state";

void draw_placeholder(cairo_t* cr, int width, int height, const std::string& placeholder) {
    double cx = width / 2.0;
    double cy = height / 2.0;
    double radius = std::min(width, height) * 0.40;

    cairo_save(cr);
    cairo_arc(cr, cx, cy, radius, 0.0, 6.283185307);
    cairo_set_source_rgba(cr, 0.45, 0.52, 0.68, 0.16);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0.55, 0.64, 0.82, 0.30);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, std::max(12.0, std::min(width, height) * 0.36));
    cairo_text_extents_t ext{};
    cairo_text_extents(cr, placeholder.c_str(), &ext);
    double tx = cx - (ext.width / 2.0 + ext.x_bearing);
    double ty = cy - (ext.height / 2.0 + ext.y_bearing);
    cairo_move_to(cr, tx, ty);
    cairo_set_source_rgba(cr, 0.75, 0.82, 0.96, 0.55);
    cairo_show_text(cr, placeholder.c_str());
    cairo_restore(cr);
}

void on_draw_sprite(GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer) {
    auto* st = static_cast<SpriteState*>(g_object_get_data(G_OBJECT(area), kSpriteStateKey));
    if (!st || !st->surface || st->width <= 0 || st->height <= 0) {
        draw_placeholder(cr, width, height, st ? st->placeholder : "?");
        return;
    }

    constexpr double pad = 2.0;
    double avail_w = std::max(1.0, width - pad * 2.0);
    double avail_h = std::max(1.0, height - pad * 2.0);
    double raw_scale = std::min(avail_w / st->width, avail_h / st->height);

    int int_scale = static_cast<int>(raw_scale);
    double scale = (int_scale >= 1 && (static_cast<double>(int_scale) / raw_scale) >= 0.60)
        ? static_cast<double>(int_scale)
        : raw_scale;

    double draw_w = st->width * scale;
    double draw_h = st->height * scale;
    double ox = std::round((width - draw_w) / 2.0);
    double oy = std::round((height - draw_h) / 2.0);

    cairo_save(cr);
    cairo_translate(cr, ox, oy);
    cairo_scale(cr, scale, scale);
    cairo_pattern_t* pat = cairo_pattern_create_for_surface(st->surface);
    cairo_pattern_set_filter(pat, CAIRO_FILTER_NEAREST);
    cairo_set_source(cr, pat);
    cairo_paint(cr);
    cairo_pattern_destroy(pat);
    cairo_restore(cr);
}

} // namespace

GtkWidget* sprite_widget_new(int size) {
    GtkWidget* area = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), size);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), size);
    gtk_widget_set_halign(area, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(area, GTK_ALIGN_CENTER);

    auto* st = new SpriteState();
    g_object_set_data_full(G_OBJECT(area), kSpriteStateKey, st, [](gpointer p) {
        delete static_cast<SpriteState*>(p);
    });
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), &on_draw_sprite, nullptr, nullptr);
    return area;
}

void sprite_widget_set(
    GtkWidget* widget,
    const SpriteImage* sprite,
    bool silhouette,
    std::array<uint8_t, 3> silhouette_rgb,
    const std::string& placeholder
) {
    auto* st = static_cast<SpriteState*>(g_object_get_data(G_OBJECT(widget), kSpriteStateKey));
    if (!st) return;

    st->placeholder = placeholder;
    st->clear_surface();

    if (!sprite || sprite->width <= 0 || sprite->height <= 0) {
        gtk_widget_queue_draw(widget);
        return;
    }

    SpriteImage sil_copy;
    const SpriteImage* effective = sprite;
    if (silhouette) {
        sil_copy = sprite->to_silhouette(silhouette_rgb);
        effective = &sil_copy;
    }

    st->pixel_buf = effective->to_cairo_argb32();
    st->width = effective->width;
    st->height = effective->height;
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, st->width);
    st->surface = cairo_image_surface_create_for_data(
        st->pixel_buf.data(), CAIRO_FORMAT_ARGB32, st->width, st->height, stride
    );
    gtk_widget_queue_draw(widget);
}

} // namespace dw
