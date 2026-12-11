#include "date_util.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace dw {

namespace {

// Civil calendar algorithms (Howard Hinnant, public domain)
int64_t days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

Date civil_from_days(int64_t z) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
    return Date{y, static_cast<int>(m), static_cast<int>(d)};
}

} // namespace

std::string Date::to_iso() const {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return std::string(buf);
}

int Date::weekday() const {
    // 1970-01-01 was Thursday (3 in Mon=0..Sun=6)
    int64_t z = days_from_civil(year, static_cast<unsigned>(month), static_cast<unsigned>(day));
    int64_t wd = (z + 3) % 7;
    if (wd < 0) wd += 7;
    return static_cast<int>(wd);
}

Date Date::add_days(int delta) const {
    int64_t z = days_from_civil(year, static_cast<unsigned>(month), static_cast<unsigned>(day));
    return civil_from_days(z + delta);
}

Date today_local() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&now, &tm_local);
    return Date{tm_local.tm_year + 1900, tm_local.tm_mon + 1, tm_local.tm_mday};
}

int current_local_hour() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&now, &tm_local);
    return tm_local.tm_hour;
}

std::string now_iso_local() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&now, &tm_local);
    char buf[80];
    std::snprintf(
        buf, sizeof(buf),
        "%04d-%02d-%02dT%02d:%02d:%02d",
        tm_local.tm_year + 1900, tm_local.tm_mon + 1, tm_local.tm_mday,
        tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec
    );
    return std::string(buf);
}

unsigned int seconds_until_next_midnight() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_r(&now, &tm_local);
    int secs_today = tm_local.tm_hour * 3600 + tm_local.tm_min * 60 + tm_local.tm_sec;
    int remaining = 86400 - secs_today + 1; // aim for 00:00:01
    if (remaining < 1) remaining = 1;
    return static_cast<unsigned int>(remaining);
}

std::optional<Date> parse_iso_date(std::string_view s) {
    if (s.size() < 10 || s[4] != '-' || s[7] != '-') return std::nullopt;
    int y = 0, m = 0, d = 0;
    if (std::sscanf(std::string(s.substr(0, 10)).c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) {
        return std::nullopt;
    }
    if (m < 1 || m > 12) return std::nullopt;
    int max_d = days_in_month(y, m);
    if (d < 1 || d > max_d) return std::nullopt;
    return Date{y, m, d};
}

bool is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int days_in_month(int year, int month) {
    static constexpr int kDays[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 30;
    if (month == 2 && is_leap_year(year)) return 29;
    return kDays[month];
}

std::pair<int, int> month_range(int year, int month) {
    Date first{year, month, 1};
    return {first.weekday(), days_in_month(year, month)};
}

std::string format_spanish_date(const Date& d) {
    const char* wd = SPANISH_WEEKDAYS_FULL[static_cast<size_t>(d.weekday())];
    const char* mo = (d.month >= 1 && d.month <= 12)
        ? SPANISH_MONTHS_SHORT[static_cast<size_t>(d.month)]
        : "";
    return std::string(wd) + " " + std::to_string(d.day) + " " + mo;
}

std::string format_spanish_month(int year, int month) {
    const char* mo = (month >= 1 && month <= 12)
        ? SPANISH_MONTHS_FULL[static_cast<size_t>(month)]
        : "";
    return std::string(mo) + " " + std::to_string(year);
}

std::string trim_string(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r')) {
        --end;
    }
    return std::string(s.substr(start, end - start));
}

std::string expand_user_path(std::string_view path) {
    if (path.empty() || path[0] != '~') {
        return std::string(path);
    }
    if (path.size() == 1 || path[1] == '/') {
        const char* home = std::getenv("HOME");
        if (home && *home) {
            return std::string(home) + std::string(path.substr(1));
        }
    }
    return std::string(path);
}

} // namespace dw
