#pragma once

#include "core/rincon_state.hpp"
#include "ui/layer_shell.hpp"

#include <gtk/gtk.h>

#include <array>
#include <random>
#include <string>

namespace dw {

class RinconWindow {
public:
    RinconWindow(GtkApplication* app, const LayerShellConfig& ls_cfg, std::string state_path, bool eco_mode);
    ~RinconWindow();

    RinconWindow(const RinconWindow&) = delete;
    RinconWindow& operator=(const RinconWindow&) = delete;

    GtkWindow* widget() const { return window_; }

private:
    struct Star { double x, y, phase; };
    struct Drop { double x, y, speed; };

    void build_ui();
    void refresh_controls();
    void set_sky(const std::string& key);
    void toggle_recreo();
    void show_note(const std::string& text);
    void on_scene_click(double x, double y);
    void draw_scene(cairo_t* cr, int w, int h);

    guint desired_anim_interval_ms(double now_mono) const;
    void reschedule_anim_timer();
    void stop_timers();

    static gboolean on_animate(gpointer user_data);
    static gboolean on_grow_tick(gpointer user_data);
    static void on_draw_scene(GtkDrawingArea* area, cairo_t* cr, int w, int h, gpointer user_data);

    std::string state_path_;
    bool eco_mode_ = false;
    RinconState state_;
    bool recreo_ = false;
    double recreo_start_mono_ = 0.0;
    double t_ = 0.0;
    double last_anim_mono_ = 0.0;
    double cat_awake_until_ = 0.0;
    double mate_boost_until_ = 0.0;
    double star_until_ = 0.0;

    std::array<Star, 22> stars_{};
    std::array<Drop, 24> drops_{};
    std::mt19937 rng_;

    guint anim_timer_id_ = 0;
    guint anim_interval_ms_ = 0;
    guint grow_timer_id_ = 0;

    GtkWindow* window_ = nullptr;
    GtkLabel* plant_pill_ = nullptr;
    GtkDrawingArea* canvas_ = nullptr;
    GtkButton* btn_auto_ = nullptr;
    GtkButton* btn_lluvia_ = nullptr;
    GtkButton* btn_tarde_ = nullptr;
    GtkButton* btn_noche_ = nullptr;
    GtkButton* recreo_btn_ = nullptr;
    GtkLabel* breath_label_ = nullptr;
    GtkLabel* note_label_ = nullptr;
};

} // namespace dw
