#pragma once

#include "core/constancia_service.hpp"

#include <gtk/gtk.h>

#include <unordered_map>

namespace dw {

class PokedexView {
public:
    explicit PokedexView(ConstanciaService& service);

    GtkWidget* widget() const { return root_; }
    void select_day(int streak_day);
    void refresh();

private:
    void build_ui();
    void render_showcase();
    void render_grid();
    GtkWidget* make_cell(int streak_day);
    void on_select_cell(int streak_day);

    ConstanciaService& service_;
    std::unordered_map<int, PokedexEntry> entries_by_day_;
    int selected_day_ = 1;
    int total_slots_ = 14;

    GtkWidget* root_ = nullptr;
    GtkLabel* stat_total_ = nullptr;
    GtkLabel* stat_semi_ = nullptr;
    GtkLabel* stat_leg_ = nullptr;
    GtkLabel* stat_shiny_ = nullptr;

    GtkWidget* showcase_card_ = nullptr;
    GtkWidget* showcase_sprite_ = nullptr;
    GtkLabel* showcase_title_ = nullptr;
    GtkBox* showcase_badges_ = nullptr;
    GtkLabel* showcase_meta_ = nullptr;

    GtkGrid* grid_ = nullptr;
};

} // namespace dw
