#pragma once

#include "core/constancia_db.hpp"
#include "core/constancia_service.hpp"
#include "core/date_util.hpp"
#include "core/pokemon.hpp"
#include "ui/calendar_widget.hpp"
#include "ui/layer_shell.hpp"
#include "ui/pokedex_view.hpp"

#include <gtk/gtk.h>

#include <array>
#include <memory>
#include <optional>
#include <string>

namespace dw {

class ConstanciaWindow {
public:
    ConstanciaWindow(
        GtkApplication* app,
        const LayerShellConfig& ls_cfg,
        const std::optional<std::string>& db_path,
        const std::optional<std::string>& colorscripts_dir
    );
    ~ConstanciaWindow();

    ConstanciaWindow(const ConstanciaWindow&) = delete;
    ConstanciaWindow& operator=(const ConstanciaWindow&) = delete;

    GtkWindow* widget() const { return window_; }

private:
    void build_ui();
    GtkWidget* build_today_page();
    GtkWidget* build_routine_creator();

    void switch_view(const char* name);
    void refresh();
    void check_and_celebrate_unlocks();
    void render_companion();
    void render_celebration_banner();
    void render_routines();
    GtkWidget* make_routine_row(const RoutineItem& item);
    void render_carryover(bool is_today);
    void render_goals();
    GtkWidget* make_goal_row(const GoalItem& goal);

    void on_save_routine();
    void on_add_goal();
    void on_toggle_routine(int routine_id);
    void on_archive_routine(int routine_id);
    void on_toggle_goal(int goal_id);
    void on_delete_goal(int goal_id);
    void on_midnight_rollover();
    void schedule_midnight_timer();

    static gboolean on_midnight_timeout(gpointer user_data);

    std::unique_ptr<ConstanciaDb> db_;
    std::unique_ptr<PokemonCatalog> catalog_;
    std::unique_ptr<ConstanciaService> service_;

    Date today_;
    Date selected_date_;
    std::optional<PokedexEntry> celebration_entry_;
    guint midnight_timer_id_ = 0;

    GtkWindow* window_ = nullptr;
    GtkButton* today_btn_ = nullptr;
    GtkLabel* streak_lbl_ = nullptr;
    GtkLabel* date_title_ = nullptr;
    GtkProgressBar* progress_bar_ = nullptr;
    GtkLabel* progress_lbl_ = nullptr;

    GtkButton* tab_today_btn_ = nullptr;
    GtkButton* tab_pokedex_btn_ = nullptr;
    GtkStack* stack_ = nullptr;
    std::unique_ptr<PokedexView> pokedex_view_;

    GtkWidget* companion_sprite_ = nullptr;
    GtkLabel* companion_title_ = nullptr;
    GtkLabel* companion_sub_ = nullptr;

    GtkWidget* unlock_banner_ = nullptr;
    GtkWidget* unlock_sprite_ = nullptr;
    GtkLabel* unlock_headline_ = nullptr;
    GtkLabel* unlock_sub_ = nullptr;

    GtkWidget* creator_box_ = nullptr;
    GtkEntry* routine_title_entry_ = nullptr;
    GtkEntry* routine_time_entry_ = nullptr;
    std::array<GtkToggleButton*, 7> wd_toggles_{};
    GtkBox* routine_list_ = nullptr;

    GtkLabel* goals_header_lbl_ = nullptr;
    GtkWidget* carryover_box_ = nullptr;
    GtkLabel* carryover_lbl_ = nullptr;
    GtkBox* goals_list_ = nullptr;
    GtkEntry* goal_entry_ = nullptr;

    std::unique_ptr<CalendarWidget> calendar_;
};

} // namespace dw
