#include "rincon_window.hpp"
#include "core/date_util.hpp"

#include <algorithm>
#include <cmath>

namespace dw {

namespace {

constexpr double kPi = 3.14159265358979323846;

double mono_now() {
    return static_cast<double>(g_get_monotonic_time()) / 1e6;
}

void rounded_rect(cairo_t* cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -kPi / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, kPi / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, kPi / 2.0, kPi);
    cairo_arc(cr, x + r, y + r, r, kPi, 3.0 * kPi / 2.0);
    cairo_close_path(cr);
}

} // namespace

RinconWindow::RinconWindow(
    GtkApplication* app,
    const LayerShellConfig& ls_cfg,
    std::string state_path,
    bool eco_mode
) : state_path_(std::move(state_path)),
    eco_mode_(eco_mode),
    state_(load_rincon_state(state_path_)),
    rng_(std::random_device{}()) {
    last_anim_mono_ = mono_now();
    recreo_start_mono_ = last_anim_mono_;

    std::uniform_real_distribution<double> sx_dist(26.0, 240.0);
    std::uniform_real_distribution<double> sy_dist(18.0, 96.0);
    std::uniform_real_distribution<double> ph_dist(0.0, 6.28);
    for (auto& s : stars_) {
        s = Star{sx_dist(rng_), sy_dist(rng_), ph_dist(rng_)};
    }

    std::uniform_real_distribution<double> dx_dist(22.0, 246.0);
    std::uniform_real_distribution<double> dy_dist(14.0, 114.0);
    std::uniform_real_distribution<double> sp_dist(35.0, 70.0);
    for (auto& d : drops_) {
        d = Drop{dx_dist(rng_), dy_dist(rng_), sp_dist(rng_)};
    }

    window_ = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(window_, "Rincón");
    gtk_widget_add_css_class(GTK_WIDGET(window_), "rincon-window");
    gtk_window_set_decorated(window_, FALSE);
    gtk_window_set_resizable(window_, FALSE);
    gtk_window_set_default_size(window_, 300, 420);

    build_ui();
    configure_layer_shell(window_, ls_cfg);
    refresh_controls();
    reschedule_anim_timer();
    grow_timer_id_ = g_timeout_add_seconds(60, &RinconWindow::on_grow_tick, this);
    gtk_window_present(window_);
}

RinconWindow::~RinconWindow() {
    stop_timers();
}

void RinconWindow::stop_timers() {
    if (anim_timer_id_ != 0) {
        g_source_remove(anim_timer_id_);
        anim_timer_id_ = 0;
        anim_interval_ms_ = 0;
    }
    if (grow_timer_id_ != 0) {
        g_source_remove(grow_timer_id_);
        grow_timer_id_ = 0;
    }
}

void RinconWindow::build_ui() {
    GtkWidget* card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(card, "rincon-card");
    gtk_widget_set_size_request(card, 300, 420);
    gtk_window_set_child(window_, card);

    // Header
    GtkWidget* header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget* brand = gtk_label_new("RINCÓN");
    gtk_widget_add_css_class(brand, "brand-label");
    gtk_widget_set_halign(brand, GTK_ALIGN_START);
    gtk_widget_set_hexpand(brand, TRUE);
    gtk_box_append(GTK_BOX(header), brand);

    plant_pill_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(plant_pill_), "plant-pill");
    gtk_box_append(GTK_BOX(header), GTK_WIDGET(plant_pill_));
    gtk_box_append(GTK_BOX(card), header);

    // Living scene canvas
    canvas_ = GTK_DRAWING_AREA(gtk_drawing_area_new());
    gtk_widget_set_size_request(GTK_WIDGET(canvas_), 268, 196);
    gtk_widget_set_halign(GTK_WIDGET(canvas_), GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(canvas_, &RinconWindow::on_draw_scene, this, nullptr);

    GtkGesture* click = gtk_gesture_click_new();
    g_signal_connect(click, "pressed", G_CALLBACK(+[](GtkGestureClick*, int, double x, double y, gpointer d) {
        static_cast<RinconWindow*>(d)->on_scene_click(x, y);
    }), this);
    gtk_widget_add_controller(GTK_WIDGET(canvas_), GTK_EVENT_CONTROLLER(click));
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(canvas_));

    // Sky mood bar
    GtkWidget* sky_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_box_set_homogeneous(GTK_BOX(sky_bar), TRUE);
    gtk_widget_add_css_class(sky_bar, "sky-bar");

    auto make_sky_btn = [&](const char* label, GCallback cb) -> GtkButton* {
        GtkWidget* btn = gtk_button_new_with_label(label);
        gtk_widget_add_css_class(btn, "sky-btn");
        g_signal_connect(btn, "clicked", cb, this);
        gtk_box_append(GTK_BOX(sky_bar), btn);
        return GTK_BUTTON(btn);
    };

    btn_auto_ = make_sky_btn("Auto", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<RinconWindow*>(d)->set_sky("auto");
    }));
    btn_lluvia_ = make_sky_btn("Lluvia", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<RinconWindow*>(d)->set_sky("lluvia");
    }));
    btn_tarde_ = make_sky_btn("Tarde", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<RinconWindow*>(d)->set_sky("tarde");
    }));
    btn_noche_ = make_sky_btn("Noche", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<RinconWindow*>(d)->set_sky("noche");
    }));
    gtk_box_append(GTK_BOX(card), sky_bar);

    // Actions row
    GtkWidget* actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(actions), TRUE);

    recreo_btn_ = GTK_BUTTON(gtk_button_new_with_label("Modo Recreo 4-7-8"));
    gtk_widget_add_css_class(GTK_WIDGET(recreo_btn_), "action-btn");
    g_signal_connect(recreo_btn_, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<RinconWindow*>(d)->toggle_recreo();
    }), this);
    gtk_box_append(GTK_BOX(actions), GTK_WIDGET(recreo_btn_));

    GtkWidget* card_btn = gtk_button_new_with_label("Tarjetita ✦");
    gtk_widget_add_css_class(card_btn, "action-btn");
    g_signal_connect(card_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<RinconWindow*>(d);
        std::uniform_int_distribution<size_t> dist(0, RINCON_BREAK_CARDS.size() - 1);
        self->show_note(RINCON_BREAK_CARDS[dist(self->rng_)]);
    }), this);
    gtk_box_append(GTK_BOX(actions), card_btn);
    gtk_box_append(GTK_BOX(card), actions);

    // Breathing cue
    breath_label_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(breath_label_), "breath-label");
    gtk_widget_set_halign(GTK_WIDGET(breath_label_), GTK_ALIGN_CENTER);
    gtk_widget_set_visible(GTK_WIDGET(breath_label_), FALSE);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(breath_label_));

    // Micro-note box
    note_label_ = GTK_LABEL(gtk_label_new("Tocá el mate, el michi, la lámpara o la ventana."));
    gtk_widget_add_css_class(GTK_WIDGET(note_label_), "note-box");
    gtk_label_set_wrap(note_label_, TRUE);
    gtk_label_set_xalign(note_label_, 0.0f);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(note_label_));
}

void RinconWindow::refresh_controls() {
    std::string pill = std::string("🌱 ") + state_.plant_stage_label();
    gtk_label_set_text(plant_pill_, pill.c_str());

    auto set_active = [](GtkButton* b, bool active) {
        if (active) gtk_widget_add_css_class(GTK_WIDGET(b), "active");
        else gtk_widget_remove_css_class(GTK_WIDGET(b), "active");
    };
    set_active(btn_auto_, state_.sky == "auto");
    set_active(btn_lluvia_, state_.sky == "lluvia");
    set_active(btn_tarde_, state_.sky == "tarde");
    set_active(btn_noche_, state_.sky == "noche");

    if (recreo_) {
        gtk_widget_add_css_class(GTK_WIDGET(recreo_btn_), "recreo-on");
        gtk_button_set_label(recreo_btn_, "Volver a Foco");
        gtk_widget_set_visible(GTK_WIDGET(breath_label_), TRUE);
    } else {
        gtk_widget_remove_css_class(GTK_WIDGET(recreo_btn_), "recreo-on");
        gtk_button_set_label(recreo_btn_, "Modo Recreo 4-7-8");
        gtk_widget_set_visible(GTK_WIDGET(breath_label_), FALSE);
    }
}

void RinconWindow::set_sky(const std::string& key) {
    state_.sky = key;
    save_rincon_state(state_path_, state_);
    refresh_controls();
    reschedule_anim_timer();
    gtk_widget_queue_draw(GTK_WIDGET(canvas_));
}

void RinconWindow::toggle_recreo() {
    recreo_ = !recreo_;
    recreo_start_mono_ = mono_now();
    if (recreo_) {
        std::uniform_int_distribution<size_t> dist(0, RINCON_BREAK_CARDS.size() - 1);
        show_note(RINCON_BREAK_CARDS[dist(rng_)]);
        gtk_label_set_text(breath_label_, format_breathing_cue(0.0).c_str());
    } else {
        show_note("De vuelta al foco. Tu plantita sigue creciendo.");
    }
    refresh_controls();
    reschedule_anim_timer();
    gtk_widget_queue_draw(GTK_WIDGET(canvas_));
}

void RinconWindow::show_note(const std::string& text) {
    gtk_label_set_text(note_label_, text.c_str());
}

void RinconWindow::on_scene_click(double x, double y) {
    double now = mono_now();
    if (x < 75.0 && y > 85.0) {
        state_.lamp = !state_.lamp;
        save_rincon_state(state_path_, state_);
        show_note(state_.lamp ? "Lámpara encendida — luz cálida." : "Lámpara apagada.");
    } else if (x >= 75.0 && x <= 128.0 && y > 115.0) {
        mate_boost_until_ = now + 4.0;
        std::uniform_int_distribution<size_t> dist(0, RINCON_MATE_NOTES.size() - 1);
        show_note(RINCON_MATE_NOTES[dist(rng_)]);
    } else if (x > 128.0 && x <= 205.0 && y > 115.0) {
        cat_awake_until_ = now + 4.5;
        std::uniform_int_distribution<size_t> dist(0, RINCON_CAT_NOTES.size() - 1);
        show_note(RINCON_CAT_NOTES[dist(rng_)]);
    } else if (x > 205.0 && y > 105.0) {
        show_note(
            std::string("Plantita: ") + state_.plant_stage_label() +
            " (" + std::to_string(state_.focus_minutes) + " min de compañía)."
        );
    } else {
        star_until_ = now + 2.0;
        show_note("Pedí un deseo rápido y seguí con lo tuyo ✦");
    }
    reschedule_anim_timer();
    gtk_widget_queue_draw(GTK_WIDGET(canvas_));
}

guint RinconWindow::desired_anim_interval_ms(double now_mono) const {
    bool interactive = recreo_ || (now_mono < cat_awake_until_) ||
                       (now_mono < mate_boost_until_) || (now_mono < star_until_);
    if (interactive) {
        return 100; // smooth 10 FPS during active interaction / breathing
    }
    if (eco_mode_) {
        return 0; // 0 FPS when idle in --eco mode
    }
    std::string sky = state_.effective_sky(current_local_hour());
    if (sky == "lluvia") {
        return 180; // ~5.5 FPS for falling rain
    }
    return 450; // ~2.2 FPS gentle twinkle & steam for noche / tarde
}

void RinconWindow::reschedule_anim_timer() {
    double now = mono_now();
    guint target = desired_anim_interval_ms(now);
    if (target == anim_interval_ms_) {
        return;
    }
    if (anim_timer_id_ != 0) {
        g_source_remove(anim_timer_id_);
        anim_timer_id_ = 0;
    }
    anim_interval_ms_ = target;
    last_anim_mono_ = now;
    if (target > 0) {
        anim_timer_id_ = g_timeout_add(target, &RinconWindow::on_animate, this);
    }
}

gboolean RinconWindow::on_animate(gpointer user_data) {
    auto* self = static_cast<RinconWindow*>(user_data);
    double now = mono_now();
    double dt = std::clamp(now - self->last_anim_mono_, 0.01, 0.5);
    self->last_anim_mono_ = now;
    self->t_ += dt;

    if (self->recreo_) {
        std::string cue = format_breathing_cue(now - self->recreo_start_mono_);
        gtk_label_set_text(self->breath_label_, cue.c_str());
    }

    gtk_widget_queue_draw(GTK_WIDGET(self->canvas_));

    guint next_interval = self->desired_anim_interval_ms(now);
    if (next_interval != self->anim_interval_ms_) {
        self->anim_timer_id_ = 0;
        self->anim_interval_ms_ = 0;
        self->reschedule_anim_timer();
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

gboolean RinconWindow::on_grow_tick(gpointer user_data) {
    auto* self = static_cast<RinconWindow*>(user_data);
    if (!self->recreo_) {
        ++self->state_.focus_minutes;
        save_rincon_state(self->state_path_, self->state_);
        self->refresh_controls();
        gtk_widget_queue_draw(GTK_WIDGET(self->canvas_));
    }
    return G_SOURCE_CONTINUE;
}

void RinconWindow::on_draw_scene(GtkDrawingArea*, cairo_t* cr, int w, int h, gpointer user_data) {
    static_cast<RinconWindow*>(user_data)->draw_scene(cr, w, h);
}

void RinconWindow::draw_scene(cairo_t* cr, int w, int h) {
    double now = mono_now();
    std::string sky = state_.effective_sky(current_local_hour());
    bool lamp_on = state_.lamp;

    // Clip to rounded frame
    rounded_rect(cr, 0, 0, w, h, 12);
    cairo_clip(cr);

    // Room wall background
    cairo_set_source_rgb(cr, 0.11, 0.12, 0.17);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);

    // Window frame & sky
    double wx = 20, wy = 12, ww = w - 40, wh = 114;
    if (sky == "tarde") {
        cairo_set_source_rgb(cr, 0.32, 0.20, 0.34);
    } else if (sky == "lluvia") {
        cairo_set_source_rgb(cr, 0.13, 0.18, 0.27);
    } else {
        cairo_set_source_rgb(cr, 0.07, 0.09, 0.18);
    }
    rounded_rect(cr, wx, wy, ww, wh, 8);
    cairo_fill(cr);

    if (sky == "tarde") {
        cairo_set_source_rgba(cr, 0.95, 0.55, 0.36, 0.45);
        cairo_rectangle(cr, wx, wy + wh - 34, ww, 34);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 1.0, 0.78, 0.45, 0.9);
        cairo_arc(cr, wx + ww * 0.72, wy + wh - 26, 13, 0, 2 * kPi);
        cairo_fill(cr);
    } else if (sky == "noche") {
        for (const auto& s : stars_) {
            double alpha = 0.35 + 0.55 * (0.5 + 0.5 * std::sin(t_ * 2.0 + s.phase));
            cairo_set_source_rgba(cr, 0.92, 0.95, 1.0, alpha);
            cairo_arc(cr, s.x, s.y, 1.2, 0, 2 * kPi);
            cairo_fill(cr);
        }
        cairo_set_source_rgba(cr, 0.96, 0.92, 0.74, 0.92);
        cairo_arc(cr, wx + ww - 36, wy + 28, 11, 0, 2 * kPi);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0.07, 0.09, 0.18);
        cairo_arc(cr, wx + ww - 31, wy + 25, 9.5, 0, 2 * kPi);
        cairo_fill(cr);
    } else {
        cairo_set_line_width(cr, 1.1);
        cairo_set_source_rgba(cr, 0.68, 0.82, 1.0, 0.42);
        for (const auto& d : drops_) {
            double dy = std::fmod(d.y + t_ * d.speed, wh);
            cairo_move_to(cr, d.x, wy + dy);
            cairo_line_to(cr, d.x - 3, wy + dy + 8);
            cairo_stroke(cr);
        }
    }

    // Shooting star on click
    if (now < star_until_) {
        double prog = 1.0 - (star_until_ - now) / 2.0;
        double sx = wx + 30 + prog * 150;
        double sy = wy + 22 + prog * 36;
        cairo_set_line_width(cr, 1.8);
        cairo_set_source_rgba(cr, 1.0, 0.96, 0.78, 1.0 - prog);
        cairo_move_to(cr, sx, sy);
        cairo_line_to(cr, sx - 24, sy - 6);
        cairo_stroke(cr);
    }

    // Window mullions & border
    cairo_set_line_width(cr, 2.0);
    cairo_set_source_rgba(cr, 0.20, 0.22, 0.30, 0.95);
    rounded_rect(cr, wx, wy, ww, wh, 8);
    cairo_stroke(cr);
    cairo_move_to(cr, wx + ww / 2.0, wy);
    cairo_line_to(cr, wx + ww / 2.0, wy + wh);
    cairo_stroke(cr);

    // Desk surface
    cairo_set_source_rgb(cr, 0.18, 0.15, 0.16);
    cairo_rectangle(cr, 0, 144, w, h - 144);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_rectangle(cr, 0, 144, w, 1.5);
    cairo_fill(cr);

    // Warm lamp glow
    if (lamp_on) {
        cairo_set_source_rgba(cr, 1.0, 0.80, 0.42, 0.14);
        cairo_arc(cr, 52, 140, 72, 0, 2 * kPi);
        cairo_fill(cr);
    }

    // Desk Lamp (left)
    cairo_set_source_rgb(cr, 0.32, 0.34, 0.42);
    cairo_rectangle(cr, 26, 152, 24, 5);
    cairo_fill(cr);
    cairo_set_line_width(cr, 3.0);
    cairo_move_to(cr, 38, 152);
    cairo_line_to(cr, 30, 114);
    cairo_line_to(cr, 48, 102);
    cairo_stroke(cr);
    if (lamp_on) {
        cairo_set_source_rgb(cr, 0.88, 0.70, 0.36);
    } else {
        cairo_set_source_rgb(cr, 0.35, 0.37, 0.44);
    }
    cairo_move_to(cr, 40, 104);
    cairo_line_to(cr, 58, 104);
    cairo_line_to(cr, 54, 94);
    cairo_line_to(cr, 44, 94);
    cairo_close_path(cr);
    cairo_fill(cr);

    // Mate (center-left)
    double mx = 100, my = 149;
    cairo_set_source_rgb(cr, 0.54, 0.34, 0.24);
    cairo_arc(cr, mx, my, 12, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.76, 0.78, 0.82);
    cairo_rectangle(cr, mx - 9, my - 13, 18, 4);
    cairo_fill(cr);
    // Bombilla
    cairo_set_line_width(cr, 2.0);
    cairo_set_source_rgb(cr, 0.82, 0.85, 0.90);
    cairo_move_to(cr, mx + 4, my - 12);
    cairo_line_to(cr, mx + 12, my - 26);
    cairo_stroke(cr);
    // Steam wisps
    double steam_amp = (now < mate_boost_until_) ? 1.6 : 0.75;
    cairo_set_line_width(cr, 1.3);
    cairo_set_source_rgba(cr, 0.92, 0.96, 1.0, 0.45 * std::min(1.3, steam_amp));
    for (int i = 0; i < 3; ++i) {
        double sx = mx - 5 + i * 5 + std::sin(t_ * 2.5 + i) * 2.5;
        double sy = my - 18 - std::fmod(t_ * 14.0 * steam_amp + i * 7.0, 20.0);
        cairo_arc(cr, sx, sy, 2.0, 0, 2 * kPi);
        cairo_stroke(cr);
    }

    // Sleeping / Awake Cat (center-right)
    double cx = 166, cy = 152;
    cairo_set_source_rgb(cr, 0.86, 0.62, 0.38);
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, 1.4, 0.85);
    cairo_arc(cr, 0, 0, 15, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_restore(cr);
    // Head & ears
    cairo_arc(cr, cx - 14, cy - 8, 9, 0, 2 * kPi);
    cairo_fill(cr);
    cairo_move_to(cr, cx - 21, cy - 13);
    cairo_line_to(cr, cx - 19, cy - 23);
    cairo_line_to(cr, cx - 13, cy - 16);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_move_to(cr, cx - 12, cy - 16);
    cairo_line_to(cr, cx - 7, cy - 23);
    cairo_line_to(cr, cx - 5, cy - 13);
    cairo_close_path(cr);
    cairo_fill(cr);
    // Eyes
    cairo_set_source_rgb(cr, 0.12, 0.12, 0.16);
    if (now < cat_awake_until_) {
        cairo_arc(cr, cx - 17, cy - 8, 1.5, 0, 2 * kPi);
        cairo_arc(cr, cx - 11, cy - 8, 1.5, 0, 2 * kPi);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 1.0, 0.46, 0.58, 0.9);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 12.0);
        cairo_move_to(cr, cx - 18, cy - 26 - std::sin(t_ * 5.0) * 3.0);
        cairo_show_text(cr, "♥");
    } else {
        cairo_set_line_width(cr, 1.3);
        cairo_move_to(cr, cx - 19, cy - 8);
        cairo_line_to(cr, cx - 15, cy - 8);
        cairo_move_to(cr, cx - 13, cy - 8);
        cairo_line_to(cr, cx - 9, cy - 8);
        cairo_stroke(cr);
    }

    // Potted Plant (right)
    double px = 232, py = 154;
    cairo_set_source_rgb(cr, 0.72, 0.38, 0.28);
    cairo_move_to(cr, px - 11, py - 10);
    cairo_line_to(cr, px + 11, py - 10);
    cairo_line_to(cr, px + 8, py + 6);
    cairo_line_to(cr, px - 8, py + 6);
    cairo_close_path(cr);
    cairo_fill(cr);

    int stage = state_.plant_stage_index();
    cairo_set_source_rgb(cr, 0.42, 0.86, 0.62);
    cairo_set_line_width(cr, 2.2);
    double stem_h = 8.0 + stage * 7.0;
    cairo_move_to(cr, px, py - 10);
    cairo_line_to(cr, px, py - 10 - stem_h);
    cairo_stroke(cr);
    if (stage >= 1) {
        cairo_arc(cr, px - 6, py - 16, 4.5, 0, 2 * kPi);
        cairo_fill(cr);
    }
    if (stage >= 2) {
        cairo_arc(cr, px + 6, py - 22, 5.0, 0, 2 * kPi);
        cairo_fill(cr);
    }
    if (stage >= 3) {
        cairo_arc(cr, px - 5, py - 28, 4.5, 0, 2 * kPi);
        cairo_fill(cr);
    }
    if (stage >= 4) {
        cairo_set_source_rgb(cr, 1.0, 0.78, 0.42);
        cairo_arc(cr, px, py - 12 - stem_h, 5.5, 0, 2 * kPi);
        cairo_fill(cr);
    }
}

} // namespace dw
