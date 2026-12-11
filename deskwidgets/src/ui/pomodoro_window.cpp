#include "pomodoro_window.hpp"
#include "core/date_util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dw {

namespace {

double monotonic_seconds() {
    return static_cast<double>(g_get_monotonic_time()) / 1e6;
}

} // namespace

PomodoroWindow::PomodoroWindow(GtkApplication* app, const LayerShellConfig& ls_cfg, std::string state_path)
    : state_path_(std::move(state_path)),
      state_(load_pomodoro_state(state_path_, today_local().to_iso())) {
    remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));

    window_ = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(window_, "Pomodoro Studio");
    gtk_widget_add_css_class(GTK_WIDGET(window_), "pomo-window");
    gtk_window_set_decorated(window_, FALSE);
    gtk_window_set_resizable(window_, FALSE);
    gtk_window_set_default_size(window_, 320, 420);

    build_ui();
    configure_layer_shell(window_, ls_cfg);
    refresh_ui();
    gtk_window_present(window_);
}

PomodoroWindow::~PomodoroWindow() {
    stop_tick_timer();
}

void PomodoroWindow::build_ui() {
    GtkWidget* card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card, "pomo-card");
    gtk_widget_set_size_request(card, 320, 420);
    gtk_window_set_child(window_, card);

    // Header
    GtkWidget* header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget* brand = gtk_label_new("POMODORO STUDIO");
    gtk_widget_add_css_class(brand, "brand-label");
    gtk_widget_set_halign(brand, GTK_ALIGN_START);
    gtk_widget_set_hexpand(brand, TRUE);
    gtk_box_append(GTK_BOX(header), brand);

    today_badge_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(today_badge_), "pomo-badge");
    gtk_box_append(GTK_BOX(header), GTK_WIDGET(today_badge_));
    gtk_box_append(GTK_BOX(card), header);

    // Phase bar
    GtkWidget* phase_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_set_homogeneous(GTK_BOX(phase_bar), TRUE);
    gtk_widget_add_css_class(phase_bar, "phase-bar");

    auto make_phase_btn = [&](const char* label, PomodoroPhase p) -> GtkButton* {
        GtkWidget* btn = gtk_button_new_with_label(label);
        gtk_widget_add_css_class(btn, "phase-btn");
        if (p == PomodoroPhase::Focus) {
            g_signal_connect(btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
                static_cast<PomodoroWindow*>(d)->set_phase(PomodoroPhase::Focus);
            }), this);
        } else if (p == PomodoroPhase::ShortBreak) {
            g_signal_connect(btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
                static_cast<PomodoroWindow*>(d)->set_phase(PomodoroPhase::ShortBreak);
            }), this);
        } else {
            g_signal_connect(btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
                static_cast<PomodoroWindow*>(d)->set_phase(PomodoroPhase::LongBreak);
            }), this);
        }
        gtk_box_append(GTK_BOX(phase_bar), btn);
        return GTK_BUTTON(btn);
    };

    btn_focus_ = make_phase_btn("Foco", PomodoroPhase::Focus);
    btn_short_ = make_phase_btn("Corto", PomodoroPhase::ShortBreak);
    btn_long_ = make_phase_btn("Largo", PomodoroPhase::LongBreak);
    gtk_box_append(GTK_BOX(card), phase_bar);

    // Ring DrawingArea
    ring_ = GTK_DRAWING_AREA(gtk_drawing_area_new());
    gtk_widget_set_size_request(GTK_WIDGET(ring_), 196, 196);
    gtk_widget_set_halign(GTK_WIDGET(ring_), GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(ring_, &PomodoroWindow::on_draw_ring, this, nullptr);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(ring_));

    // Controls row
    GtkWidget* controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(controls, GTK_ALIGN_CENTER);

    GtkWidget* minus_btn = gtk_button_new_with_label("−5");
    gtk_widget_add_css_class(minus_btn, "icon-btn");
    gtk_widget_set_tooltip_text(minus_btn, "Restar 5 minutos");
    g_signal_connect(minus_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<PomodoroWindow*>(d)->adjust_minutes(-5);
    }), this);
    gtk_box_append(GTK_BOX(controls), minus_btn);

    start_btn_ = GTK_BUTTON(gtk_button_new_with_label("Iniciar"));
    gtk_widget_add_css_class(GTK_WIDGET(start_btn_), "primary-btn");
    g_signal_connect(start_btn_, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<PomodoroWindow*>(d)->toggle_run();
    }), this);
    gtk_box_append(GTK_BOX(controls), GTK_WIDGET(start_btn_));

    GtkWidget* reset_btn = gtk_button_new_with_label("↺");
    gtk_widget_add_css_class(reset_btn, "icon-btn");
    gtk_widget_set_tooltip_text(reset_btn, "Reiniciar fase");
    g_signal_connect(reset_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<PomodoroWindow*>(d)->reset_timer();
    }), this);
    gtk_box_append(GTK_BOX(controls), reset_btn);

    GtkWidget* skip_btn = gtk_button_new_with_label("⏭");
    gtk_widget_add_css_class(skip_btn, "icon-btn");
    gtk_widget_set_tooltip_text(skip_btn, "Siguiente fase");
    g_signal_connect(skip_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<PomodoroWindow*>(d)->advance_phase(false);
    }), this);
    gtk_box_append(GTK_BOX(controls), skip_btn);

    GtkWidget* plus_btn = gtk_button_new_with_label("+5");
    gtk_widget_add_css_class(plus_btn, "icon-btn");
    gtk_widget_set_tooltip_text(plus_btn, "Sumar 5 minutos");
    g_signal_connect(plus_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<PomodoroWindow*>(d)->adjust_minutes(5);
    }), this);
    gtk_box_append(GTK_BOX(controls), plus_btn);

    gtk_box_append(GTK_BOX(card), controls);

    // Cycle indicator
    cycle_label_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(cycle_label_), "cycle-label");
    gtk_widget_set_halign(GTK_WIDGET(cycle_label_), GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(cycle_label_));

    // Focus task entry
    task_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(task_entry_), "task-entry");
    gtk_entry_set_placeholder_text(task_entry_, "¿En qué te enfocás ahora?");
    gtk_editable_set_text(GTK_EDITABLE(task_entry_), state_.task.c_str());
    g_signal_connect(task_entry_, "changed", G_CALLBACK(+[](GtkEditable* ed, gpointer d) {
        auto* self = static_cast<PomodoroWindow*>(d);
        self->state_.task = gtk_editable_get_text(ed);
        save_pomodoro_state(self->state_path_, self->state_);
    }), this);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(task_entry_));
}

void PomodoroWindow::set_phase(PomodoroPhase phase) {
    stop_tick_timer();
    phase_ = phase;
    running_ = false;
    remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));
    refresh_ui();
}

void PomodoroWindow::adjust_minutes(int delta) {
    if (running_) return;
    state_.adjust_minutes(phase_, delta);
    save_pomodoro_state(state_path_, state_);
    remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));
    refresh_ui();
}

void PomodoroWindow::toggle_run() {
    if (running_) {
        remaining_sec_ = std::max(0.0, target_end_mono_ - monotonic_seconds());
        running_ = false;
        stop_tick_timer();
    } else {
        if (remaining_sec_ <= 0.5) {
            remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));
        }
        running_ = true;
        target_end_mono_ = monotonic_seconds() + remaining_sec_;
        start_tick_timer();
    }
    refresh_ui();
}

void PomodoroWindow::reset_timer() {
    stop_tick_timer();
    running_ = false;
    remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));
    refresh_ui();
}

void PomodoroWindow::advance_phase(bool completed) {
    stop_tick_timer();
    running_ = false;
    phase_ = state_.advance_phase(phase_, completed, today_local().to_iso());
    if (completed) {
        save_pomodoro_state(state_path_, state_);
    }
    remaining_sec_ = static_cast<double>(state_.duration_seconds(phase_));
    refresh_ui();
}

void PomodoroWindow::start_tick_timer() {
    if (timer_id_ == 0) {
        last_drawn_sec_ = static_cast<int>(std::ceil(remaining_sec_));
        timer_id_ = g_timeout_add(500, &PomodoroWindow::on_tick, this);
    }
}

void PomodoroWindow::stop_tick_timer() {
    if (timer_id_ != 0) {
        g_source_remove(timer_id_);
        timer_id_ = 0;
    }
}

gboolean PomodoroWindow::on_tick(gpointer user_data) {
    auto* self = static_cast<PomodoroWindow*>(user_data);
    if (!self->running_) {
        self->timer_id_ = 0;
        return G_SOURCE_REMOVE;
    }

    double rem = self->target_end_mono_ - monotonic_seconds();
    if (rem <= 0.0) {
        self->remaining_sec_ = 0.0;
        self->timer_id_ = 0;
        play_pomodoro_chime_async();
        self->advance_phase(true);
        return G_SOURCE_REMOVE;
    }

    self->remaining_sec_ = rem;
    int sec = static_cast<int>(std::ceil(rem));
    if (sec != self->last_drawn_sec_) {
        self->last_drawn_sec_ = sec;
        gtk_widget_queue_draw(GTK_WIDGET(self->ring_));
    }
    return G_SOURCE_CONTINUE;
}

void PomodoroWindow::refresh_ui() {
    std::string badge = "🍅 " + std::to_string(state_.completed_today) + " hoy";
    gtk_label_set_text(today_badge_, badge.c_str());

    auto update_phase_btn = [&](GtkButton* btn, PomodoroPhase p, const char* active_cls) {
        gtk_widget_remove_css_class(GTK_WIDGET(btn), "active-focus");
        gtk_widget_remove_css_class(GTK_WIDGET(btn), "active-short");
        gtk_widget_remove_css_class(GTK_WIDGET(btn), "active-long");
        if (phase_ == p) {
            gtk_widget_add_css_class(GTK_WIDGET(btn), active_cls);
        }
    };
    update_phase_btn(btn_focus_, PomodoroPhase::Focus, "active-focus");
    update_phase_btn(btn_short_, PomodoroPhase::ShortBreak, "active-short");
    update_phase_btn(btn_long_, PomodoroPhase::LongBreak, "active-long");

    gtk_button_set_label(start_btn_, running_ ? "Pausar" : "Iniciar");
    gtk_widget_remove_css_class(GTK_WIDGET(start_btn_), "mode-short");
    gtk_widget_remove_css_class(GTK_WIDGET(start_btn_), "mode-long");
    if (phase_ == PomodoroPhase::ShortBreak) {
        gtk_widget_add_css_class(GTK_WIDGET(start_btn_), "mode-short");
    } else if (phase_ == PomodoroPhase::LongBreak) {
        gtk_widget_add_css_class(GTK_WIDGET(start_btn_), "mode-long");
    }

    int in_cycle = state_.cycle_count % 4;
    std::string dots;
    for (int i = 0; i < 4; ++i) {
        if (i > 0) dots += "  ";
        dots += (i < in_cycle) ? "●" : "○";
    }
    std::string cycle_txt = "Ciclo:  " + dots + "   (" + std::to_string(in_cycle) + "/4)";
    gtk_label_set_text(cycle_label_, cycle_txt.c_str());

    last_drawn_sec_ = static_cast<int>(std::ceil(remaining_sec_));
    gtk_widget_queue_draw(GTK_WIDGET(ring_));
}

void PomodoroWindow::on_draw_ring(GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer user_data) {
    static_cast<PomodoroWindow*>(user_data)->draw_ring(cr, width, height);
}

void PomodoroWindow::draw_ring(cairo_t* cr, int width, int height) {
    constexpr double kPi = 3.14159265358979323846;
    double cx = width / 2.0;
    double cy = height / 2.0;
    double radius = std::min(width, height) / 2.0 - 12.0;
    double total = static_cast<double>(state_.duration_seconds(phase_));
    double frac = total > 0.0 ? std::clamp(remaining_sec_ / total, 0.0, 1.0) : 0.0;
    const auto& meta = phase_meta(phase_);
    double r = meta.rgb[0], g = meta.rgb[1], b = meta.rgb[2];

    // Track
    cairo_set_line_width(cr, 9.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_arc(cr, cx, cy, radius, 0.0, 2.0 * kPi);
    cairo_stroke(cr);

    // Progress arc
    if (frac > 0.001) {
        double start_angle = -kPi / 2.0;
        double end_angle = start_angle + 2.0 * kPi * frac;
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_width(cr, 9.0);
        cairo_set_source_rgba(cr, r, g, b, 0.92);
        cairo_arc(cr, cx, cy, radius, start_angle, end_angle);
        cairo_stroke(cr);
    }

    // Time text
    int secs = std::max(0, static_cast<int>(std::ceil(remaining_sec_)));
    int mm = secs / 60;
    int ss = secs % 60;
    char time_buf[16];
    std::snprintf(time_buf, sizeof(time_buf), "%02d:%02d", mm, ss);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 36.0);
    cairo_text_extents_t ext{};
    cairo_text_extents(cr, time_buf, &ext);
    cairo_set_source_rgba(cr, 0.96, 0.97, 1.0, 0.96);
    cairo_move_to(cr, cx - ext.width / 2.0 - ext.x_bearing, cy + 6.0);
    cairo_show_text(cr, time_buf);

    // Status subtitle
    const char* sub = running_ ? "EN CURSO" : meta.label_upper;
    cairo_set_font_size(cr, 11.0);
    cairo_text_extents_t ext2{};
    cairo_text_extents(cr, sub, &ext2);
    cairo_set_source_rgba(cr, r, g, b, 0.85);
    cairo_move_to(cr, cx - ext2.width / 2.0 - ext2.x_bearing, cy + 28.0);
    cairo_show_text(cr, sub);
}

} // namespace dw
