#pragma once

#include "core/pomodoro_state.hpp"
#include "ui/layer_shell.hpp"

#include <gtk/gtk.h>

#include <string>

namespace dw {

class PomodoroWindow {
public:
    PomodoroWindow(GtkApplication* app, const LayerShellConfig& ls_cfg, std::string state_path);
    ~PomodoroWindow();

    PomodoroWindow(const PomodoroWindow&) = delete;
    PomodoroWindow& operator=(const PomodoroWindow&) = delete;

    GtkWindow* widget() const { return window_; }

private:
    void build_ui();
    void refresh_ui();
    void set_phase(PomodoroPhase phase);
    void adjust_minutes(int delta);
    void toggle_run();
    void reset_timer();
    void advance_phase(bool completed);
    void start_tick_timer();
    void stop_tick_timer();
    void draw_ring(cairo_t* cr, int width, int height);

    static gboolean on_tick(gpointer user_data);
    static void on_draw_ring(GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer user_data);

    std::string state_path_;
    PomodoroState state_;
    PomodoroPhase phase_ = PomodoroPhase::Focus;
    bool running_ = false;
    double remaining_sec_ = 25.0 * 60.0;
    double target_end_mono_ = 0.0;
    int last_drawn_sec_ = -1;
    guint timer_id_ = 0;

    GtkWindow* window_ = nullptr;
    GtkLabel* today_badge_ = nullptr;
    GtkButton* btn_focus_ = nullptr;
    GtkButton* btn_short_ = nullptr;
    GtkButton* btn_long_ = nullptr;
    GtkDrawingArea* ring_ = nullptr;
    GtkButton* start_btn_ = nullptr;
    GtkLabel* cycle_label_ = nullptr;
    GtkEntry* task_entry_ = nullptr;
};

} // namespace dw
