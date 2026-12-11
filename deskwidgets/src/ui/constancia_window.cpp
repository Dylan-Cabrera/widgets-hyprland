#include "constancia_window.hpp"
#include "ui/sprite_widget.hpp"

#include <algorithm>
#include <cstdio>

namespace dw {

namespace {

std::optional<PokedexEntry> pick_celebration_entry(const std::vector<PokedexEntry>& entries) {
    if (entries.empty()) return std::nullopt;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (it->is_weekly_milestone()) return *it;
    }
    return entries.back();
}

void clear_box(GtkBox* box) {
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(box));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(box, child);
        child = next;
    }
}

struct IdCallbackData {
    ConstanciaWindow* self;
    int id;
};

} // namespace

ConstanciaWindow::ConstanciaWindow(
    GtkApplication* app,
    const LayerShellConfig& ls_cfg,
    const std::optional<std::string>& db_path,
    const std::optional<std::string>& colorscripts_dir
) : db_(std::make_unique<ConstanciaDb>(db_path)),
    catalog_(std::make_unique<PokemonCatalog>(colorscripts_dir)),
    service_(std::make_unique<ConstanciaService>(*db_, *catalog_)),
    today_(today_local()),
    selected_date_(today_) {
    window_ = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(window_, "Constancia");
    gtk_widget_add_css_class(GTK_WIDGET(window_), "constancia-window");
    gtk_window_set_default_size(window_, 360, 680);
    gtk_window_set_resizable(window_, FALSE);
    gtk_window_set_decorated(window_, FALSE);

    build_ui();
    configure_layer_shell(window_, ls_cfg);

    check_and_celebrate_unlocks();
    refresh();
    schedule_midnight_timer();
    gtk_window_present(window_);
}

ConstanciaWindow::~ConstanciaWindow() {
    if (midnight_timer_id_ != 0) {
        g_source_remove(midnight_timer_id_);
        midnight_timer_id_ = 0;
    }
}

void ConstanciaWindow::schedule_midnight_timer() {
    if (midnight_timer_id_ != 0) {
        g_source_remove(midnight_timer_id_);
        midnight_timer_id_ = 0;
    }
    unsigned int secs = seconds_until_next_midnight();
    midnight_timer_id_ = g_timeout_add_seconds(secs, &ConstanciaWindow::on_midnight_timeout, this);
}

gboolean ConstanciaWindow::on_midnight_timeout(gpointer user_data) {
    auto* self = static_cast<ConstanciaWindow*>(user_data);
    self->midnight_timer_id_ = 0;
    self->on_midnight_rollover();
    self->schedule_midnight_timer();
    return G_SOURCE_REMOVE;
}

void ConstanciaWindow::on_midnight_rollover() {
    Date new_today = today_local();
    bool was_viewing_today = (selected_date_ == today_);
    today_ = new_today;
    if (was_viewing_today) {
        selected_date_ = new_today;
        calendar_->set_month(new_today.year, new_today.month);
    }
    refresh();
}

void ConstanciaWindow::build_ui() {
    GtkWidget* card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(card, "constancia-card");
    gtk_widget_set_size_request(card, 360, 680);
    gtk_window_set_child(window_, card);

    // Header
    GtkWidget* top_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget* brand = gtk_label_new("CONSTANCIA");
    gtk_widget_add_css_class(brand, "brand-label");
    gtk_widget_set_halign(brand, GTK_ALIGN_START);
    gtk_widget_set_hexpand(brand, TRUE);

    today_btn_ = GTK_BUTTON(gtk_button_new_with_label("Hoy"));
    gtk_widget_add_css_class(GTK_WIDGET(today_btn_), "today-btn");
    gtk_widget_set_visible(GTK_WIDGET(today_btn_), FALSE);
    g_signal_connect(today_btn_, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        self->selected_date_ = self->today_;
        self->calendar_->set_month(self->today_.year, self->today_.month);
        self->switch_view("today");
        self->refresh();
    }), this);

    streak_lbl_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(streak_lbl_), "streak-pill");

    gtk_box_append(GTK_BOX(top_row), brand);
    gtk_box_append(GTK_BOX(top_row), GTK_WIDGET(today_btn_));
    gtk_box_append(GTK_BOX(top_row), GTK_WIDGET(streak_lbl_));
    gtk_box_append(GTK_BOX(card), top_row);

    date_title_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(date_title_), "date-title");
    gtk_widget_set_halign(GTK_WIDGET(date_title_), GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(date_title_));

    // Progress bar + counter
    GtkWidget* prog_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    progress_bar_ = GTK_PROGRESS_BAR(gtk_progress_bar_new());
    gtk_widget_add_css_class(GTK_WIDGET(progress_bar_), "constancia-progress");
    gtk_widget_set_hexpand(GTK_WIDGET(progress_bar_), TRUE);
    gtk_widget_set_valign(GTK_WIDGET(progress_bar_), GTK_ALIGN_CENTER);

    progress_lbl_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(progress_lbl_), "progress-counter");

    gtk_box_append(GTK_BOX(prog_row), GTK_WIDGET(progress_bar_));
    gtk_box_append(GTK_BOX(prog_row), GTK_WIDGET(progress_lbl_));
    gtk_box_append(GTK_BOX(card), prog_row);

    // Segmented view switcher
    GtkWidget* tab_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(tab_bar, "tab-bar");
    gtk_box_set_homogeneous(GTK_BOX(tab_bar), TRUE);

    tab_today_btn_ = GTK_BUTTON(gtk_button_new_with_label("Hoy"));
    gtk_widget_add_css_class(GTK_WIDGET(tab_today_btn_), "tab-btn");
    gtk_widget_add_css_class(GTK_WIDGET(tab_today_btn_), "is-active");
    g_signal_connect(tab_today_btn_, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->switch_view("today");
    }), this);

    tab_pokedex_btn_ = GTK_BUTTON(gtk_button_new_with_label("Pokédex (0)"));
    gtk_widget_add_css_class(GTK_WIDGET(tab_pokedex_btn_), "tab-btn");
    g_signal_connect(tab_pokedex_btn_, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->switch_view("pokedex");
    }), this);

    gtk_box_append(GTK_BOX(tab_bar), GTK_WIDGET(tab_today_btn_));
    gtk_box_append(GTK_BOX(tab_bar), GTK_WIDGET(tab_pokedex_btn_));
    gtk_box_append(GTK_BOX(card), tab_bar);

    // View stack
    stack_ = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(stack_, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(stack_, 140);
    gtk_widget_set_vexpand(GTK_WIDGET(stack_), TRUE);
    gtk_box_append(GTK_BOX(card), GTK_WIDGET(stack_));

    GtkWidget* today_page = build_today_page();
    pokedex_view_ = std::make_unique<PokedexView>(*service_);

    gtk_stack_add_named(stack_, today_page, "today");
    gtk_stack_add_named(stack_, pokedex_view_->widget(), "pokedex");
    gtk_stack_set_visible_child_name(stack_, "today");
}

GtkWidget* ConstanciaWindow::build_today_page() {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_vexpand(page, TRUE);

    // Companion strip
    GtkWidget* companion_btn = gtk_button_new();
    gtk_widget_add_css_class(companion_btn, "companion-card");
    gtk_widget_set_tooltip_text(companion_btn, "Abrir Pokédex");
    g_signal_connect(companion_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        if (auto latest = self->service_->get_latest_pokedex_entry(); latest) {
            self->pokedex_view_->select_day(latest->streak_day);
        }
        self->switch_view("pokedex");
    }), this);

    GtkWidget* comp_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    companion_sprite_ = sprite_widget_new(42);
    gtk_box_append(GTK_BOX(comp_row), companion_sprite_);

    GtkWidget* comp_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(comp_text, TRUE);
    gtk_widget_set_valign(comp_text, GTK_ALIGN_CENTER);

    companion_title_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(companion_title_), "companion-title");
    gtk_widget_set_halign(GTK_WIDGET(companion_title_), GTK_ALIGN_START);
    gtk_label_set_ellipsize(companion_title_, PANGO_ELLIPSIZE_END);

    companion_sub_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(companion_sub_), "companion-sub");
    gtk_widget_set_halign(GTK_WIDGET(companion_sub_), GTK_ALIGN_START);
    gtk_label_set_ellipsize(companion_sub_, PANGO_ELLIPSIZE_END);

    gtk_box_append(GTK_BOX(comp_text), GTK_WIDGET(companion_title_));
    gtk_box_append(GTK_BOX(comp_text), GTK_WIDGET(companion_sub_));
    gtk_box_append(GTK_BOX(comp_row), comp_text);

    GtkWidget* chevron = gtk_label_new("›");
    gtk_widget_add_css_class(chevron, "companion-chevron");
    gtk_box_append(GTK_BOX(comp_row), chevron);

    gtk_button_set_child(GTK_BUTTON(companion_btn), comp_row);
    gtk_box_append(GTK_BOX(page), companion_btn);

    // Unlock celebration banner
    unlock_banner_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(unlock_banner_, "unlock-banner");
    gtk_widget_set_visible(unlock_banner_, FALSE);

    unlock_sprite_ = sprite_widget_new(48);
    gtk_box_append(GTK_BOX(unlock_banner_), unlock_sprite_);

    GtkWidget* u_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(u_text, TRUE);
    gtk_widget_set_valign(u_text, GTK_ALIGN_CENTER);

    unlock_headline_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(unlock_headline_), "unlock-headline");
    gtk_widget_set_halign(GTK_WIDGET(unlock_headline_), GTK_ALIGN_START);
    gtk_label_set_ellipsize(unlock_headline_, PANGO_ELLIPSIZE_END);

    unlock_sub_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(unlock_sub_), "unlock-sub");
    gtk_widget_set_halign(GTK_WIDGET(unlock_sub_), GTK_ALIGN_START);
    gtk_label_set_ellipsize(unlock_sub_, PANGO_ELLIPSIZE_END);

    gtk_box_append(GTK_BOX(u_text), GTK_WIDGET(unlock_headline_));
    gtk_box_append(GTK_BOX(u_text), GTK_WIDGET(unlock_sub_));
    gtk_box_append(GTK_BOX(unlock_banner_), u_text);

    GtkWidget* u_actions = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_valign(u_actions, GTK_ALIGN_CENTER);

    GtkWidget* u_view_btn = gtk_button_new_with_label("Ver");
    gtk_widget_add_css_class(u_view_btn, "unlock-view-btn");
    g_signal_connect(u_view_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        auto entry = self->celebration_entry_;
        self->celebration_entry_.reset();
        if (entry) self->pokedex_view_->select_day(entry->streak_day);
        self->switch_view("pokedex");
        self->refresh();
    }), this);

    GtkWidget* u_close_btn = gtk_button_new_with_label("×");
    gtk_widget_add_css_class(u_close_btn, "row-delete-btn");
    gtk_widget_set_tooltip_text(u_close_btn, "Cerrar aviso");
    g_signal_connect(u_close_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        self->celebration_entry_.reset();
        gtk_widget_set_visible(self->unlock_banner_, FALSE);
    }), this);

    gtk_box_append(GTK_BOX(u_actions), u_view_btn);
    gtk_box_append(GTK_BOX(u_actions), u_close_btn);
    gtk_box_append(GTK_BOX(unlock_banner_), u_actions);
    gtk_box_append(GTK_BOX(page), unlock_banner_);

    // Scrollable middle (Routines + Goals)
    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_box_append(GTK_BOX(page), scroll);

    GtkWidget* body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(body, 2);
    gtk_widget_set_margin_bottom(body, 2);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), body);

    // Routines header
    GtkWidget* routine_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* r_title = gtk_label_new("Rutina diaria");
    gtk_widget_add_css_class(r_title, "section-header");
    gtk_widget_set_halign(r_title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(r_title, TRUE);

    GtkWidget* add_routine_btn = gtk_button_new_with_label("+");
    gtk_widget_add_css_class(add_routine_btn, "icon-btn");
    gtk_widget_set_tooltip_text(add_routine_btn, "Agregar rutina diaria");
    g_signal_connect(add_routine_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        bool vis = !gtk_widget_get_visible(self->creator_box_);
        gtk_widget_set_visible(self->creator_box_, vis);
        if (vis) gtk_widget_grab_focus(GTK_WIDGET(self->routine_title_entry_));
    }), this);

    gtk_box_append(GTK_BOX(routine_hdr), r_title);
    gtk_box_append(GTK_BOX(routine_hdr), add_routine_btn);
    gtk_box_append(GTK_BOX(body), routine_hdr);

    creator_box_ = build_routine_creator();
    gtk_widget_set_visible(creator_box_, FALSE);
    gtk_box_append(GTK_BOX(body), creator_box_);

    routine_list_ = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 6));
    gtk_box_append(GTK_BOX(body), GTK_WIDGET(routine_list_));

    // Goals header
    GtkWidget* goals_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    goals_header_lbl_ = GTK_LABEL(gtk_label_new("Metas de hoy"));
    gtk_widget_add_css_class(GTK_WIDGET(goals_header_lbl_), "section-header");
    gtk_widget_set_halign(GTK_WIDGET(goals_header_lbl_), GTK_ALIGN_START);
    gtk_widget_set_hexpand(GTK_WIDGET(goals_header_lbl_), TRUE);
    gtk_box_append(GTK_BOX(goals_hdr), GTK_WIDGET(goals_header_lbl_));
    gtk_box_append(GTK_BOX(body), goals_hdr);

    // Yesterday carry-over banner
    carryover_box_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(carryover_box_, "carryover-banner");
    carryover_lbl_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(carryover_lbl_), "carryover-label");
    gtk_widget_set_halign(GTK_WIDGET(carryover_lbl_), GTK_ALIGN_START);
    gtk_widget_set_hexpand(GTK_WIDGET(carryover_lbl_), TRUE);

    GtkWidget* carryover_btn = gtk_button_new_with_label("Mover a hoy");
    gtk_widget_add_css_class(carryover_btn, "carryover-btn");
    g_signal_connect(carryover_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<ConstanciaWindow*>(d);
        self->service_->carry_over_yesterday_goals(self->today_);
        self->refresh();
    }), this);

    gtk_box_append(GTK_BOX(carryover_box_), GTK_WIDGET(carryover_lbl_));
    gtk_box_append(GTK_BOX(carryover_box_), carryover_btn);
    gtk_widget_set_visible(carryover_box_, FALSE);
    gtk_box_append(GTK_BOX(body), carryover_box_);

    goals_list_ = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 6));
    gtk_box_append(GTK_BOX(body), GTK_WIDGET(goals_list_));

    // Inline goal input
    GtkWidget* goal_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    goal_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(goal_entry_), "constancia-entry");
    gtk_entry_set_placeholder_text(goal_entry_, "Agregar meta...");
    gtk_widget_set_hexpand(GTK_WIDGET(goal_entry_), TRUE);
    g_signal_connect(goal_entry_, "activate", G_CALLBACK(+[](GtkEntry*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->on_add_goal();
    }), this);

    GtkWidget* goal_add_btn = gtk_button_new_with_label("+");
    gtk_widget_add_css_class(goal_add_btn, "icon-btn");
    gtk_widget_set_tooltip_text(goal_add_btn, "Agregar meta");
    g_signal_connect(goal_add_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->on_add_goal();
    }), this);

    gtk_box_append(GTK_BOX(goal_row), GTK_WIDGET(goal_entry_));
    gtk_box_append(GTK_BOX(goal_row), goal_add_btn);
    gtk_box_append(GTK_BOX(body), goal_row);

    // Bottom mini-calendar
    GtkWidget* divider = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(divider, "section-divider");
    gtk_box_append(GTK_BOX(page), divider);

    calendar_ = std::make_unique<CalendarWidget>(
        [this](const Date& target) {
            selected_date_ = target;
            refresh();
        },
        [this](int, int) {
            refresh();
        }
    );
    gtk_box_append(GTK_BOX(page), calendar_->widget());

    return page;
}

GtkWidget* ConstanciaWindow::build_routine_creator() {
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(box, "creator-box");

    routine_title_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(routine_title_entry_), "constancia-entry");
    gtk_entry_set_placeholder_text(routine_title_entry_, "Ej: Estudio enfocado (45 min)");
    g_signal_connect(routine_title_entry_, "activate", G_CALLBACK(+[](GtkEntry*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->on_save_routine();
    }), this);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(routine_title_entry_));

    GtkWidget* row2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    routine_time_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(routine_time_entry_), "constancia-entry");
    gtk_entry_set_placeholder_text(routine_time_entry_, "Hora (ej. 09:00)");
    gtk_widget_set_hexpand(GTK_WIDGET(routine_time_entry_), TRUE);
    g_signal_connect(routine_time_entry_, "activate", G_CALLBACK(+[](GtkEntry*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->on_save_routine();
    }), this);

    GtkWidget* save_btn = gtk_button_new_with_label("Guardar");
    gtk_widget_add_css_class(save_btn, "save-btn");
    g_signal_connect(save_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        static_cast<ConstanciaWindow*>(d)->on_save_routine();
    }), this);

    gtk_box_append(GTK_BOX(row2), GTK_WIDGET(routine_time_entry_));
    gtk_box_append(GTK_BOX(row2), save_btn);
    gtk_box_append(GTK_BOX(box), row2);

    GtkWidget* wd_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_set_homogeneous(GTK_BOX(wd_row), TRUE);
    for (size_t i = 0; i < 7; ++i) {
        GtkWidget* tb = gtk_toggle_button_new_with_label(SPANISH_WEEKDAYS_SHORT[i]);
        gtk_widget_add_css_class(tb, "weekday-pill");
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(tb), TRUE);
        wd_toggles_[i] = GTK_TOGGLE_BUTTON(tb);
        gtk_box_append(GTK_BOX(wd_row), tb);
    }
    gtk_box_append(GTK_BOX(box), wd_row);
    return box;
}

void ConstanciaWindow::switch_view(const char* name) {
    gtk_stack_set_visible_child_name(stack_, name);
    if (std::string_view(name) == "today") {
        gtk_widget_add_css_class(GTK_WIDGET(tab_today_btn_), "is-active");
        gtk_widget_remove_css_class(GTK_WIDGET(tab_pokedex_btn_), "is-active");
    } else {
        gtk_widget_add_css_class(GTK_WIDGET(tab_pokedex_btn_), "is-active");
        gtk_widget_remove_css_class(GTK_WIDGET(tab_today_btn_), "is-active");
        pokedex_view_->refresh();
    }
}

void ConstanciaWindow::refresh() {
    bool is_today = (selected_date_ == today_);
    gtk_label_set_text(date_title_, format_spanish_date(selected_date_).c_str());
    gtk_widget_set_visible(GTK_WIDGET(today_btn_), !is_today);

    int streak = service_->get_streak(today_);
    std::string streak_txt = "🔥 " + std::to_string(streak) + (streak == 1 ? " día" : " días");
    gtk_label_set_text(streak_lbl_, streak_txt.c_str());
    if (streak == 0) gtk_widget_add_css_class(GTK_WIDGET(streak_lbl_), "streak-zero");
    else gtk_widget_remove_css_class(GTK_WIDGET(streak_lbl_), "streak-zero");

    auto [done, total] = service_->get_day_progress(selected_date_);
    double frac = total > 0 ? std::clamp(static_cast<double>(done) / total, 0.0, 1.0) : 0.0;
    gtk_progress_bar_set_fraction(progress_bar_, frac);
    std::string prog_txt = std::to_string(done) + " / " + std::to_string(total) + (is_today ? " hoy" : "");
    gtk_label_set_text(progress_lbl_, prog_txt.c_str());

    PokedexStats stats = service_->get_pokedex_stats();
    std::string pk_lbl = "Pokédex (" + std::to_string(stats.total_unlocked) + ")";
    gtk_button_set_label(tab_pokedex_btn_, pk_lbl.c_str());
    render_companion();
    render_celebration_banner();

    render_routines();

    gtk_label_set_text(goals_header_lbl_, is_today ? "Metas de hoy" : "Metas del día");
    render_carryover(is_today);
    render_goals();

    auto summaries = service_->get_month_summary(calendar_->year(), calendar_->month());
    calendar_->update_view(selected_date_, today_, summaries);

    const char* cur_page = gtk_stack_get_visible_child_name(stack_);
    if (cur_page && std::string_view(cur_page) == "pokedex") {
        pokedex_view_->refresh();
    }
}

void ConstanciaWindow::check_and_celebrate_unlocks() {
    auto newly = service_->evaluate_streak_unlocks(today_);
    auto picked = pick_celebration_entry(newly);
    if (picked.has_value()) {
        celebration_entry_ = picked;
    }
}

void ConstanciaWindow::render_companion() {
    auto latest = service_->get_latest_pokedex_entry();
    auto ms = service_->get_weekly_milestone_status(today_);
    const char* next_icon = (ms.next_tier == TIER_LEGENDARY) ? "♛" : "★";
    const char* next_label = tier_label_es(ms.next_tier);

    if (latest.has_value()) {
        const SpriteImage* sp = catalog_->load_sprite(latest->pokemon_name, latest->is_shiny);
        sprite_widget_set(companion_sprite_, sp, false);
        std::string title = latest->display_name + (latest->is_shiny ? " ✨" : "") +
                            " · Día " + std::to_string(latest->streak_day);
        std::string sub = "Sem. " + std::to_string(ms.week_number) + ": " +
                          std::to_string(ms.days_into_week) + "/7 · Próx: " +
                          next_icon + " " + next_label;
        gtk_label_set_text(companion_title_, title.c_str());
        gtk_label_set_text(companion_sub_, sub.c_str());
    } else {
        const SpriteImage* sil = catalog_->load_sprite("pikachu", false);
        sprite_widget_set(companion_sprite_, sil, true, {78, 92, 122}, "?");
        gtk_label_set_text(companion_title_, "Tu Pokédex te espera");
        std::string sub = std::string("Completá 1 tarea hoy · D7: ") + next_icon + " " + next_label;
        gtk_label_set_text(companion_sub_, sub.c_str());
    }
}

void ConstanciaWindow::render_celebration_banner() {
    if (!celebration_entry_.has_value()) {
        gtk_widget_set_visible(unlock_banner_, FALSE);
        return;
    }
    const auto& entry = *celebration_entry_;
    gtk_widget_remove_css_class(unlock_banner_, "tier-normal");
    gtk_widget_remove_css_class(unlock_banner_, "tier-semi-legendary");
    gtk_widget_remove_css_class(unlock_banner_, "tier-legendary");

    std::string headline;
    if (entry.tier == TIER_LEGENDARY) {
        gtk_widget_add_css_class(unlock_banner_, "tier-legendary");
        headline = "¡META SEMANAL! ♛ Legendario (D" + std::to_string(entry.streak_day) + ")";
    } else if (entry.tier == TIER_SEMI_LEGENDARY) {
        gtk_widget_add_css_class(unlock_banner_, "tier-semi-legendary");
        headline = "¡META SEMANAL! ★ Semi-Legendario (D" + std::to_string(entry.streak_day) + ")";
    } else {
        gtk_widget_add_css_class(unlock_banner_, "tier-normal");
        headline = "¡Nuevo Pokémon! Día " + std::to_string(entry.streak_day);
    }

    const SpriteImage* sp = catalog_->load_sprite(entry.pokemon_name, entry.is_shiny);
    sprite_widget_set(unlock_sprite_, sp, false);
    gtk_label_set_text(unlock_headline_, headline.c_str());

    char num_buf[16];
    std::snprintf(num_buf, sizeof(num_buf), "#%03d ", entry.dex_number);
    std::string sub = std::string(num_buf) + entry.display_name + (entry.is_shiny ? " · ✨ Shiny" : "");
    gtk_label_set_text(unlock_sub_, sub.c_str());
    gtk_widget_set_visible(unlock_banner_, TRUE);
}

void ConstanciaWindow::render_routines() {
    clear_box(routine_list_);

    if (!service_->has_any_active_routines()) {
        GtkWidget* empty = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_add_css_class(empty, "empty-box");
        GtkWidget* msg = gtk_label_new("Todavía no tenés una rutina de estudio cargada.");
        gtk_widget_add_css_class(msg, "muted-hint");
        gtk_label_set_wrap(GTK_LABEL(msg), TRUE);
        gtk_label_set_xalign(GTK_LABEL(msg), 0.0f);

        GtkWidget* starter_btn = gtk_button_new_with_label("Cargar rutina de estudio ejemplo");
        gtk_widget_add_css_class(starter_btn, "starter-btn");
        g_signal_connect(starter_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
            auto* self = static_cast<ConstanciaWindow*>(d);
            self->service_->seed_starter_routines();
            self->refresh();
        }), this);

        gtk_box_append(GTK_BOX(empty), msg);
        gtk_box_append(GTK_BOX(empty), starter_btn);
        gtk_box_append(routine_list_, empty);
        return;
    }

    auto items = service_->list_routines_for_date(selected_date_);
    if (items.empty()) {
        GtkWidget* lbl = gtk_label_new("Sin rutinas programadas para este día.");
        gtk_widget_add_css_class(lbl, "muted-hint");
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        gtk_box_append(routine_list_, lbl);
        return;
    }

    for (const auto& item : items) {
        gtk_box_append(routine_list_, make_routine_row(item));
    }
}

GtkWidget* ConstanciaWindow::make_routine_row(const RoutineItem& item) {
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(row, "item-row");

    GtkWidget* check = gtk_check_button_new();
    gtk_check_button_set_active(GTK_CHECK_BUTTON(check), item.done);
    auto* tdata = new IdCallbackData{this, item.id};
    g_signal_connect_data(
        check, "toggled",
        G_CALLBACK(+[](GtkCheckButton*, gpointer p) {
            auto* cd = static_cast<IdCallbackData*>(p);
            cd->self->on_toggle_routine(cd->id);
        }),
        tdata,
        +[](gpointer p, GClosure*) { delete static_cast<IdCallbackData*>(p); },
        G_CONNECT_DEFAULT
    );

    GtkWidget* title = gtk_label_new(item.title.c_str());
    gtk_widget_add_css_class(title, "item-title");
    if (item.done) gtk_widget_add_css_class(title, "done");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);

    gtk_box_append(GTK_BOX(row), check);
    gtk_box_append(GTK_BOX(row), title);

    if (!item.time_hint.empty()) {
        GtkWidget* t_lbl = gtk_label_new(item.time_hint.c_str());
        gtk_widget_add_css_class(t_lbl, "time-pill");
        gtk_box_append(GTK_BOX(row), t_lbl);
    }

    GtkWidget* del_btn = gtk_button_new_with_label("×");
    gtk_widget_add_css_class(del_btn, "row-delete-btn");
    gtk_widget_set_tooltip_text(del_btn, "Archivar rutina");
    auto* ddata = new IdCallbackData{this, item.id};
    g_signal_connect_data(
        del_btn, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer p) {
            auto* cd = static_cast<IdCallbackData*>(p);
            cd->self->on_archive_routine(cd->id);
        }),
        ddata,
        +[](gpointer p, GClosure*) { delete static_cast<IdCallbackData*>(p); },
        G_CONNECT_DEFAULT
    );
    gtk_box_append(GTK_BOX(row), del_btn);
    return row;
}

void ConstanciaWindow::render_carryover(bool is_today) {
    if (!is_today) {
        gtk_widget_set_visible(carryover_box_, FALSE);
        return;
    }
    int pending = service_->count_yesterday_pending_goals(today_);
    if (pending <= 0) {
        gtk_widget_set_visible(carryover_box_, FALSE);
        return;
    }
    std::string txt = std::to_string(pending) + (pending == 1 ? " pendiente de ayer" : " pendientes de ayer");
    gtk_label_set_text(carryover_lbl_, txt.c_str());
    gtk_widget_set_visible(carryover_box_, TRUE);
}

void ConstanciaWindow::render_goals() {
    clear_box(goals_list_);
    auto goals = service_->list_goals_for_date(selected_date_);
    if (goals.empty()) {
        GtkWidget* lbl = gtk_label_new("Sin metas para este día.");
        gtk_widget_add_css_class(lbl, "muted-hint");
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        gtk_box_append(goals_list_, lbl);
        return;
    }
    for (const auto& g : goals) {
        gtk_box_append(goals_list_, make_goal_row(g));
    }
}

GtkWidget* ConstanciaWindow::make_goal_row(const GoalItem& goal) {
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(row, "item-row");

    GtkWidget* check = gtk_check_button_new();
    gtk_check_button_set_active(GTK_CHECK_BUTTON(check), goal.done);
    auto* tdata = new IdCallbackData{this, goal.id};
    g_signal_connect_data(
        check, "toggled",
        G_CALLBACK(+[](GtkCheckButton*, gpointer p) {
            auto* cd = static_cast<IdCallbackData*>(p);
            cd->self->on_toggle_goal(cd->id);
        }),
        tdata,
        +[](gpointer p, GClosure*) { delete static_cast<IdCallbackData*>(p); },
        G_CONNECT_DEFAULT
    );

    GtkWidget* title = gtk_label_new(goal.title.c_str());
    gtk_widget_add_css_class(title, "item-title");
    if (goal.done) gtk_widget_add_css_class(title, "done");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);

    GtkWidget* del_btn = gtk_button_new_with_label("×");
    gtk_widget_add_css_class(del_btn, "row-delete-btn");
    gtk_widget_set_tooltip_text(del_btn, "Eliminar meta");
    auto* ddata = new IdCallbackData{this, goal.id};
    g_signal_connect_data(
        del_btn, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer p) {
            auto* cd = static_cast<IdCallbackData*>(p);
            cd->self->on_delete_goal(cd->id);
        }),
        ddata,
        +[](gpointer p, GClosure*) { delete static_cast<IdCallbackData*>(p); },
        G_CONNECT_DEFAULT
    );

    gtk_box_append(GTK_BOX(row), check);
    gtk_box_append(GTK_BOX(row), title);
    gtk_box_append(GTK_BOX(row), del_btn);
    return row;
}

void ConstanciaWindow::on_save_routine() {
    std::string title = trim_string(gtk_editable_get_text(GTK_EDITABLE(routine_title_entry_)));
    if (title.empty()) return;
    std::string time_hint = trim_string(gtk_editable_get_text(GTK_EDITABLE(routine_time_entry_)));
    std::vector<int> wds;
    for (int i = 0; i < 7; ++i) {
        if (gtk_toggle_button_get_active(wd_toggles_[static_cast<size_t>(i)])) {
            wds.push_back(i);
        }
    }
    if (wds.empty()) wds = {0, 1, 2, 3, 4, 5, 6};
    service_->add_routine(title, time_hint, wds);
    gtk_editable_set_text(GTK_EDITABLE(routine_title_entry_), "");
    gtk_editable_set_text(GTK_EDITABLE(routine_time_entry_), "");
    for (auto* tb : wd_toggles_) gtk_toggle_button_set_active(tb, TRUE);
    gtk_widget_set_visible(creator_box_, FALSE);
    refresh();
}

void ConstanciaWindow::on_add_goal() {
    std::string title = trim_string(gtk_editable_get_text(GTK_EDITABLE(goal_entry_)));
    if (title.empty()) return;
    service_->add_goal(title, selected_date_);
    gtk_editable_set_text(GTK_EDITABLE(goal_entry_), "");
    refresh();
}

void ConstanciaWindow::on_toggle_routine(int routine_id) {
    bool done = service_->toggle_routine(routine_id, selected_date_);
    if (done) check_and_celebrate_unlocks();
    refresh();
}

void ConstanciaWindow::on_archive_routine(int routine_id) {
    service_->archive_routine(routine_id);
    refresh();
}

void ConstanciaWindow::on_toggle_goal(int goal_id) {
    bool done = service_->toggle_goal(goal_id);
    if (done) check_and_celebrate_unlocks();
    refresh();
}

void ConstanciaWindow::on_delete_goal(int goal_id) {
    service_->delete_goal(goal_id);
    refresh();
}

} // namespace dw
