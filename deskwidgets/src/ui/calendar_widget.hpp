#pragma once

#include "core/constancia_service.hpp"
#include "core/date_util.hpp"

#include <gtk/gtk.h>

#include <functional>
#include <map>

namespace dw {

class CalendarWidget {
public:
    CalendarWidget(
        std::function<void(const Date&)> on_select_date,
        std::function<void(int, int)> on_month_changed
    );

    GtkWidget* widget() const { return root_; }
    int year() const { return year_; }
    int month() const { return month_; }

    void set_month(int year, int month);
    void update_view(const Date& selected, const Date& today, const std::map<Date, DaySummary>& summaries);

private:
    void render();
    void clear_grid();

    std::function<void(const Date&)> on_select_date_;
    std::function<void(int, int)> on_month_changed_;

    int year_ = 2026;
    int month_ = 1;
    Date selected_;
    Date today_;
    std::map<Date, DaySummary> summaries_;

    GtkWidget* root_ = nullptr;
    GtkLabel* month_label_ = nullptr;
    GtkGrid* grid_ = nullptr;
};

} // namespace dw
