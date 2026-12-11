#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dw {

struct Date {
    int year = 1970;
    int month = 1; // 1..12
    int day = 1;   // 1..31

    bool operator==(const Date&) const = default;
    auto operator<=>(const Date&) const = default;

    std::string to_iso() const;
    // Monday = 0 .. Sunday = 6 (matches Python date.weekday())
    int weekday() const;
    Date add_days(int delta) const;
};

Date today_local();
int current_local_hour();
std::string now_iso_local();
unsigned int seconds_until_next_midnight();

std::optional<Date> parse_iso_date(std::string_view s);

bool is_leap_year(int year);
int days_in_month(int year, int month);
// Returns {first_weekday (0=Mon..6=Sun), num_days}
std::pair<int, int> month_range(int year, int month);

inline constexpr std::array<const char*, 7> SPANISH_WEEKDAYS_FULL = {
    "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado", "Domingo"
};

inline constexpr std::array<const char*, 7> SPANISH_WEEKDAYS_SHORT = {
    "L", "M", "X", "J", "V", "S", "D"
};

inline constexpr std::array<const char*, 13> SPANISH_MONTHS_SHORT = {
    "", "ene", "feb", "mar", "abr", "may", "jun",
    "jul", "ago", "sep", "oct", "nov", "dic"
};

inline constexpr std::array<const char*, 13> SPANISH_MONTHS_FULL = {
    "", "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
    "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
};

std::string format_spanish_date(const Date& d);
std::string format_spanish_month(int year, int month);

std::string trim_string(std::string_view s);
std::string expand_user_path(std::string_view path);

} // namespace dw
