#include "calendar_widget.hpp"

namespace dw {

namespace {

struct DayClickData {
    CalendarWidget* self;
    std::function<void(const Date&)>* cb;
    Date target;
};

} // namespace

CalendarWidget::CalendarWidget(
    std::function<void(const Date&)> on_select_date,
    std::function<void(int, int)> on_month_changed
) : on_select_date_(std::move(on_select_date)),
    on_month_changed_(std::move(on_month_changed)) {
    Date t = today_local();
    year_ = t.year;
    month_ = t.month;
    selected_ = t;
    today_ = t;

    root_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);

    // Month nav bar
    GtkWidget* nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* prev_btn = gtk_button_new_with_label("‹");
    gtk_widget_add_css_class(prev_btn, "icon-btn");
    g_signal_connect(prev_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<CalendarWidget*>(d);
        if (self->month_ == 1) {
            --self->year_;
            self->month_ = 12;
        } else {
            --self->month_;
        }
        if (self->on_month_changed_) self->on_month_changed_(self->year_, self->month_);
    }), this);

    month_label_ = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(month_label_), "calendar-month-label");
    gtk_widget_set_hexpand(GTK_WIDGET(month_label_), TRUE);

    GtkWidget* next_btn = gtk_button_new_with_label("›");
    gtk_widget_add_css_class(next_btn, "icon-btn");
    g_signal_connect(next_btn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
        auto* self = static_cast<CalendarWidget*>(d);
        if (self->month_ == 12) {
            ++self->year_;
            self->month_ = 1;
        } else {
            ++self->month_;
        }
        if (self->on_month_changed_) self->on_month_changed_(self->year_, self->month_);
    }), this);

    gtk_box_append(GTK_BOX(nav), prev_btn);
    gtk_box_append(GTK_BOX(nav), GTK_WIDGET(month_label_));
    gtk_box_append(GTK_BOX(nav), next_btn);
    gtk_box_append(GTK_BOX(root_), nav);

    // Weekday header row
    GtkWidget* wd_grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(wd_grid), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(wd_grid), 2);
    for (int col = 0; col < 7; ++col) {
        GtkWidget* lbl = gtk_label_new(SPANISH_WEEKDAYS_SHORT[static_cast<size_t>(col)]);
        gtk_widget_add_css_class(lbl, "calendar-wd-header");
        gtk_grid_attach(GTK_GRID(wd_grid), lbl, col, 0, 1, 1);
    }
    gtk_box_append(GTK_BOX(root_), wd_grid);

    // Days grid
    grid_ = GTK_GRID(gtk_grid_new());
    gtk_grid_set_column_homogeneous(grid_, TRUE);
    gtk_grid_set_row_homogeneous(grid_, TRUE);
    gtk_grid_set_column_spacing(grid_, 2);
    gtk_grid_set_row_spacing(grid_, 2);
    gtk_box_append(GTK_BOX(root_), GTK_WIDGET(grid_));
}

void CalendarWidget::set_month(int year, int month) {
    year_ = year;
    month_ = month;
}

void CalendarWidget::update_view(
    const Date& selected,
    const Date& today,
    const std::map<Date, DaySummary>& summaries
) {
    selected_ = selected;
    today_ = today;
    summaries_ = summaries;
    render();
}

void CalendarWidget::clear_grid() {
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(grid_));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_grid_remove(grid_, child);
        child = next;
    }
}

void CalendarWidget::render() {
    std::string month_txt = format_spanish_month(year_, month_);
    gtk_label_set_text(month_label_, month_txt.c_str());
    clear_grid();

    auto [first_wd, num_days] = month_range(year_, month_);
    int row = 0;
    int col = first_wd;

    for (int day_num = 1; day_num <= num_days; ++day_num) {
        Date d{year_, month_, day_num};
        auto it = summaries_.find(d);
        const DaySummary* summary = (it != summaries_.end()) ? &it->second : nullptr;
        std::string status = summary ? summary->status : "none";

        GtkWidget* btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "cal-day-btn");
        if (d == today_) gtk_widget_add_css_class(btn, "is-today");
        if (d == selected_) gtk_widget_add_css_class(btn, "is-selected");

        GtkWidget* cell_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_halign(cell_box, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(cell_box, GTK_ALIGN_CENTER);

        std::string num_str = std::to_string(day_num);
        GtkWidget* num_lbl = gtk_label_new(num_str.c_str());
        GtkWidget* dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_halign(dot, GTK_ALIGN_CENTER);
        gtk_widget_add_css_class(dot, "cal-dot");
        if (status == "complete") {
            gtk_widget_add_css_class(dot, "status-complete");
        } else if (status == "partial") {
            gtk_widget_add_css_class(dot, "status-partial");
        }

        gtk_box_append(GTK_BOX(cell_box), num_lbl);
        gtk_box_append(GTK_BOX(cell_box), dot);
        gtk_button_set_child(GTK_BUTTON(btn), cell_box);

        if (summary && summary->items_total() > 0) {
            std::string tip = num_str + ": " + std::to_string(summary->done_total()) + "/" +
                              std::to_string(summary->items_total()) + " completadas";
            gtk_widget_set_tooltip_text(btn, tip.c_str());
        }

        auto* data = new DayClickData{this, &on_select_date_, d};
        g_signal_connect_data(
            btn,
            "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer p) {
                auto* cd = static_cast<DayClickData*>(p);
                if (cd->cb && *cd->cb) (*cd->cb)(cd->target);
            }),
            data,
            +[](gpointer p, GClosure*) { delete static_cast<DayClickData*>(p); },
            G_CONNECT_DEFAULT
        );

        gtk_grid_attach(grid_, btn, col, row, 1, 1);

        ++col;
        if (col == 7) {
            col = 0;
            ++row;
        }
    }
}

} // namespace dw
