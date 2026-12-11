#include "pokedex_view.hpp"
#include "core/date_util.hpp"
#include "core/pokemon.hpp"
#include "ui/sprite_widget.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

namespace dw {

namespace {

const char* tier_icon(std::string_view tier) {
    if (tier == TIER_LEGENDARY) return "♛";
    if (tier == TIER_SEMI_LEGENDARY) return "★";
    return "";
}

const char* tier_css_class(std::string_view tier) {
    if (tier == TIER_LEGENDARY) return "tier-legendary";
    if (tier == TIER_SEMI_LEGENDARY) return "tier-semi-legendary";
    return "tier-normal";
}

const char* locked_silhouette_name(std::string_view tier) {
    if (tier == TIER_LEGENDARY) return "mewtwo";
    if (tier == TIER_SEMI_LEGENDARY) return "dragonite";
    return "pikachu";
}

std::array<uint8_t, 3> silhouette_rgb_for_tier(std::string_view tier) {
    if (tier == TIER_LEGENDARY) return {126, 92, 166};
    if (tier == TIER_SEMI_LEGENDARY) return {132, 108, 66};
    return {82, 96, 126};
}

void clear_box(GtkBox* box) {
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(box));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(box, child);
        child = next;
    }
}

void clear_grid(GtkGrid* grid) {
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(grid));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_grid_remove(grid, child);
        child = next;
    }
}

struct CellClickData {
    PokedexView* self;
    int streak_day;
};

} // namespace

PokedexView::PokedexView(ConstanciaService& service) : service_(service) {
    build_ui();
}

void PokedexView::build_ui() {
    root_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    // Stats strip
    GtkWidget* stats_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    stat_total_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(stat_total_), "pokedex-stat-pill");

    stat_semi_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(stat_semi_), "pokedex-stat-pill");
    gtk_widget_add_css_class(GTK_WIDGET(stat_semi_), "tier-semi-legendary");

    stat_leg_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(stat_leg_), "pokedex-stat-pill");
    gtk_widget_add_css_class(GTK_WIDGET(stat_leg_), "tier-legendary");

    stat_shiny_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(stat_shiny_), "pokedex-stat-pill");
    gtk_widget_add_css_class(GTK_WIDGET(stat_shiny_), "pill-shiny");

    gtk_box_append(GTK_BOX(stats_row), GTK_WIDGET(stat_total_));
    gtk_box_append(GTK_BOX(stats_row), GTK_WIDGET(stat_semi_));
    gtk_box_append(GTK_BOX(stats_row), GTK_WIDGET(stat_leg_));
    gtk_box_append(GTK_BOX(stats_row), GTK_WIDGET(stat_shiny_));
    gtk_box_append(GTK_BOX(root_), stats_row);

    // Showcase card
    showcase_card_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(showcase_card_, "pokedex-showcase");

    showcase_sprite_ = sprite_widget_new(82);
    gtk_box_append(GTK_BOX(showcase_card_), showcase_sprite_);

    GtkWidget* info_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_hexpand(info_box, TRUE);
    gtk_widget_set_valign(info_box, GTK_ALIGN_CENTER);

    showcase_title_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(showcase_title_), "showcase-title");
    gtk_widget_set_halign(GTK_WIDGET(showcase_title_), GTK_ALIGN_START);
    gtk_label_set_ellipsize(showcase_title_, PANGO_ELLIPSIZE_END);

    showcase_badges_ = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5));

    showcase_meta_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(showcase_meta_), "showcase-meta");
    gtk_widget_set_halign(GTK_WIDGET(showcase_meta_), GTK_ALIGN_START);
    gtk_label_set_wrap(showcase_meta_, TRUE);
    gtk_label_set_xalign(showcase_meta_, 0.0f);

    gtk_box_append(GTK_BOX(info_box), GTK_WIDGET(showcase_title_));
    gtk_box_append(GTK_BOX(info_box), GTK_WIDGET(showcase_badges_));
    gtk_box_append(GTK_BOX(info_box), GTK_WIDGET(showcase_meta_));
    gtk_box_append(GTK_BOX(showcase_card_), info_box);
    gtk_box_append(GTK_BOX(root_), showcase_card_);

    // Grid header
    GtkWidget* grid_hdr = gtk_label_new("Entradas por día de racha");
    gtk_widget_add_css_class(grid_hdr, "section-header");
    gtk_widget_set_halign(grid_hdr, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(root_), grid_hdr);

    // Scrollable 3-column grid
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);

    grid_ = GTK_GRID(gtk_grid_new());
    gtk_grid_set_column_homogeneous(grid_, TRUE);
    gtk_grid_set_column_spacing(grid_, 6);
    gtk_grid_set_row_spacing(grid_, 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(grid_), 4);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(grid_));
    gtk_box_append(GTK_BOX(root_), scroll);
}

void PokedexView::select_day(int streak_day) {
    selected_day_ = std::max(1, streak_day);
    refresh();
}

void PokedexView::refresh() {
    entries_by_day_.clear();
    for (auto& e : service_.list_pokedex_entries()) {
        entries_by_day_.emplace(e.streak_day, std::move(e));
    }
    PokedexStats stats = service_.get_pokedex_stats();

    std::string t_tot = "📖 " + std::to_string(stats.total_unlocked);
    std::string tip_tot = std::to_string(stats.total_unlocked) + " Pokémon desbloqueados";
    gtk_label_set_text(stat_total_, t_tot.c_str());
    gtk_widget_set_tooltip_text(GTK_WIDGET(stat_total_), tip_tot.c_str());

    std::string t_semi = "★ " + std::to_string(stats.semi_legendary_count);
    std::string tip_semi = std::to_string(stats.semi_legendary_count) + " Semi-Legendarios";
    gtk_label_set_text(stat_semi_, t_semi.c_str());
    gtk_widget_set_tooltip_text(GTK_WIDGET(stat_semi_), tip_semi.c_str());

    std::string t_leg = "♛ " + std::to_string(stats.legendary_count);
    std::string tip_leg = std::to_string(stats.legendary_count) + " Legendarios";
    gtk_label_set_text(stat_leg_, t_leg.c_str());
    gtk_widget_set_tooltip_text(GTK_WIDGET(stat_leg_), tip_leg.c_str());

    std::string t_shiny = "✨ " + std::to_string(stats.shiny_count);
    std::string tip_shiny = std::to_string(stats.shiny_count) + " Shinies";
    gtk_label_set_text(stat_shiny_, t_shiny.c_str());
    gtk_widget_set_tooltip_text(GTK_WIDGET(stat_shiny_), tip_shiny.c_str());

    int max_day = stats.max_streak_day;
    total_slots_ = std::max(14, ((max_day / 7) + 1) * 7);
    if (selected_day_ > total_slots_) {
        selected_day_ = max_day > 0 ? max_day : 1;
    }

    render_showcase();
    render_grid();
}

void PokedexView::render_showcase() {
    gtk_widget_remove_css_class(showcase_card_, "tier-normal");
    gtk_widget_remove_css_class(showcase_card_, "tier-semi-legendary");
    gtk_widget_remove_css_class(showcase_card_, "tier-legendary");
    clear_box(showcase_badges_);

    int day = selected_day_;
    auto it = entries_by_day_.find(day);
    const PokedexEntry* entry = (it != entries_by_day_.end()) ? &it->second : nullptr;
    std::string tier = entry ? entry->tier : tier_for_streak_day(day);
    gtk_widget_add_css_class(showcase_card_, tier_css_class(tier));

    if (entry) {
        const SpriteImage* sp = service_.catalog().load_sprite(entry->pokemon_name, entry->is_shiny);
        sprite_widget_set(showcase_sprite_, sp, false);

        char num_buf[16];
        std::snprintf(num_buf, sizeof(num_buf), "#%03d ", entry->dex_number);
        std::string title = std::string(num_buf) + entry->display_name;
        gtk_label_set_text(showcase_title_, title.c_str());

        const char* icon = tier_icon(entry->tier);
        std::string tier_txt = (*icon)
            ? (std::string(icon) + " " + tier_label_es(entry->tier))
            : std::string(tier_label_es(entry->tier));
        GtkWidget* tier_pill = gtk_label_new(tier_txt.c_str());
        gtk_widget_add_css_class(tier_pill, "tier-pill");
        gtk_widget_add_css_class(tier_pill, tier_css_class(entry->tier));
        gtk_box_append(showcase_badges_, tier_pill);

        if (entry->is_shiny) {
            GtkWidget* shiny_pill = gtk_label_new("✨ Shiny");
            gtk_widget_add_css_class(shiny_pill, "tier-pill");
            gtk_widget_add_css_class(shiny_pill, "pill-shiny");
            gtk_box_append(showcase_badges_, shiny_pill);
        }

        const Date& d = entry->unlocked_date;
        const char* mo = (d.month >= 1 && d.month <= 12) ? SPANISH_MONTHS_SHORT[static_cast<size_t>(d.month)] : "";
        std::string meta = "Día " + std::to_string(entry->streak_day) + " de racha · Capturado el " +
                           std::to_string(d.day) + " " + mo + " " + std::to_string(d.year);
        gtk_label_set_text(showcase_meta_, meta.c_str());
    } else {
        const SpriteImage* sil = service_.catalog().load_sprite(locked_silhouette_name(tier), false);
        sprite_widget_set(showcase_sprite_, sil, true, silhouette_rgb_for_tier(tier), "?");

        std::string title = "Día " + std::to_string(day) + " · ???";
        gtk_label_set_text(showcase_title_, title.c_str());

        const char* icon = tier_icon(tier);
        if (tier != TIER_NORMAL) {
            std::string ptxt = std::string(icon) + " Meta: " + tier_label_es(tier);
            GtkWidget* pill = gtk_label_new(ptxt.c_str());
            gtk_widget_add_css_class(pill, "tier-pill");
            gtk_widget_add_css_class(pill, tier_css_class(tier));
            gtk_box_append(showcase_badges_, pill);
        } else {
            GtkWidget* pill = gtk_label_new("Bloqueado");
            gtk_widget_add_css_class(pill, "tier-pill");
            gtk_widget_add_css_class(pill, "tier-normal");
            gtk_box_append(showcase_badges_, pill);
        }

        std::string hint;
        if (tier == TIER_SEMI_LEGENDARY) {
            hint = "Alcanzá " + std::to_string(day) + " días de racha para un Semi-Legendario.";
        } else if (tier == TIER_LEGENDARY) {
            hint = "Alcanzá " + std::to_string(day) + " días de racha para un Legendario.";
        } else {
            hint = "Alcanzá " + std::to_string(day) + " días de racha para desbloquear.";
        }
        gtk_label_set_text(showcase_meta_, hint.c_str());
    }
}

void PokedexView::render_grid() {
    clear_grid(grid_);
    constexpr int cols = 3;
    for (int idx = 0; idx < total_slots_; ++idx) {
        int day = idx + 1;
        gtk_grid_attach(grid_, make_cell(day), idx % cols, idx / cols, 1, 1);
    }
}

GtkWidget* PokedexView::make_cell(int streak_day) {
    auto it = entries_by_day_.find(streak_day);
    const PokedexEntry* entry = (it != entries_by_day_.end()) ? &it->second : nullptr;
    std::string tier = entry ? entry->tier : tier_for_streak_day(streak_day);

    GtkWidget* btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "pokedex-cell");
    gtk_widget_add_css_class(btn, entry ? "is-unlocked" : "is-locked");
    gtk_widget_add_css_class(btn, tier_css_class(tier));
    if (streak_day == selected_day_) {
        gtk_widget_add_css_class(btn, "is-selected");
    }

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_halign(box, GTK_ALIGN_FILL);

    GtkWidget* top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    std::string d_str = "D" + std::to_string(streak_day);
    GtkWidget* day_lbl = gtk_label_new(d_str.c_str());
    gtk_widget_add_css_class(day_lbl, "cell-day-label");
    gtk_widget_set_halign(day_lbl, GTK_ALIGN_START);
    gtk_widget_set_hexpand(day_lbl, TRUE);
    gtk_box_append(GTK_BOX(top), day_lbl);

    std::string marker;
    if (entry && entry->is_shiny) marker += "✨";
    const char* icon = tier_icon(tier);
    if (*icon) marker += icon;
    if (!marker.empty()) {
        GtkWidget* m_lbl = gtk_label_new(marker.c_str());
        gtk_widget_add_css_class(m_lbl, "cell-marker");
        gtk_box_append(GTK_BOX(top), m_lbl);
    }
    gtk_box_append(GTK_BOX(box), top);

    GtkWidget* sprite_w = sprite_widget_new(42);
    std::string name_text;
    if (entry) {
        const SpriteImage* sp = service_.catalog().load_sprite(entry->pokemon_name, entry->is_shiny);
        sprite_widget_set(sprite_w, sp, false);
        name_text = entry->display_name;
    } else {
        sprite_widget_set(sprite_w, nullptr, false, {78, 92, 122}, (*icon) ? std::string(icon) : "?");
        if (tier == TIER_LEGENDARY) name_text = "Legendario";
        else if (tier == TIER_SEMI_LEGENDARY) name_text = "Semi-Leg.";
        else name_text = "???";
    }
    gtk_box_append(GTK_BOX(box), sprite_w);

    GtkWidget* name_lbl = gtk_label_new(name_text.c_str());
    gtk_widget_add_css_class(name_lbl, "cell-name-label");
    gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(name_lbl), 10);
    gtk_box_append(GTK_BOX(box), name_lbl);

    gtk_button_set_child(GTK_BUTTON(btn), box);

    auto* cd = new CellClickData{this, streak_day};
    g_signal_connect_data(
        btn,
        "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer p) {
            auto* d = static_cast<CellClickData*>(p);
            d->self->on_select_cell(d->streak_day);
        }),
        cd,
        +[](gpointer p, GClosure*) { delete static_cast<CellClickData*>(p); },
        G_CONNECT_DEFAULT
    );

    return btn;
}

void PokedexView::on_select_cell(int streak_day) {
    selected_day_ = streak_day;
    render_showcase();
    render_grid();
}

} // namespace dw
