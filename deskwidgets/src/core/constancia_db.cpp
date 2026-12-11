#include "constancia_db.hpp"
#include "date_util.hpp"

#include <cstdlib>
#include <filesystem>
#include <stdexcept>

namespace dw {

namespace {

constexpr const char* kSchemaSql = R"SQL(
CREATE TABLE IF NOT EXISTS routines (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL,
    time_hint TEXT NOT NULL DEFAULT '',
    weekdays TEXT NOT NULL DEFAULT '0,1,2,3,4,5,6',
    sort_order INTEGER NOT NULL DEFAULT 0,
    archived INTEGER NOT NULL DEFAULT 0,
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS routine_logs (
    routine_id INTEGER NOT NULL,
    log_date TEXT NOT NULL,
    completed_at TEXT NOT NULL,
    PRIMARY KEY (routine_id, log_date),
    FOREIGN KEY (routine_id) REFERENCES routines(id)
);

CREATE TABLE IF NOT EXISTS goals (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL,
    target_date TEXT NOT NULL,
    done INTEGER NOT NULL DEFAULT 0,
    completed_at TEXT,
    created_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS pokedex_unlocks (
    streak_day INTEGER PRIMARY KEY,
    pokemon_name TEXT NOT NULL,
    dex_number INTEGER NOT NULL,
    tier TEXT NOT NULL CHECK (tier IN ('normal', 'semi_legendary', 'legendary')),
    is_shiny INTEGER NOT NULL DEFAULT 0,
    unlocked_date TEXT NOT NULL,
    unlocked_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_routine_logs_date ON routine_logs (log_date);
CREATE INDEX IF NOT EXISTS idx_goals_target_date ON goals (target_date);
)SQL";

struct StmtGuard {
    sqlite3_stmt* stmt = nullptr;
    StmtGuard(sqlite3* db, const char* sql) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("SQLite prepare failed: ") + sqlite3_errmsg(db));
        }
    }
    ~StmtGuard() {
        if (stmt) sqlite3_finalize(stmt);
    }
    StmtGuard(const StmtGuard&) = delete;
    StmtGuard& operator=(const StmtGuard&) = delete;
};

std::string col_text(sqlite3_stmt* stmt, int col) {
    const unsigned char* txt = sqlite3_column_text(stmt, col);
    return txt ? reinterpret_cast<const char*>(txt) : std::string();
}

} // namespace

std::string resolve_constancia_db_path(const std::optional<std::string>& explicit_path) {
    if (explicit_path && !explicit_path->empty()) {
        if (*explicit_path == ":memory:") return ":memory:";
        return expand_user_path(*explicit_path);
    }
    const char* env_path = std::getenv("CONSTANCIA_DB");
    if (env_path && *env_path) {
        if (std::string_view(env_path) == ":memory:") return ":memory:";
        return expand_user_path(env_path);
    }
    return expand_user_path("~/.local/share/constancia/constancia.db");
}

ConstanciaDb::ConstanciaDb(const std::optional<std::string>& path)
    : path_(resolve_constancia_db_path(path)) {
    if (path_ != ":memory:") {
        std::filesystem::path p(path_);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    }

    if (sqlite3_open(path_.c_str(), &db_) != SQLITE_OK) {
        std::string msg = db_ ? sqlite3_errmsg(db_) : "unknown error";
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        throw std::runtime_error("SQLite open failed: " + msg);
    }

    exec_simple("PRAGMA foreign_keys = ON;");
    if (path_ != ":memory:") {
        exec_simple("PRAGMA journal_mode = WAL;");
    }
    exec_simple(kSchemaSql);
}

ConstanciaDb::~ConstanciaDb() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void ConstanciaDb::exec_simple(const char* sql) const {
    char* errmsg = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errmsg);
    if (rc != SQLITE_OK) {
        std::string msg = errmsg ? errmsg : sqlite3_errmsg(db_);
        if (errmsg) sqlite3_free(errmsg);
        throw std::runtime_error("SQLite exec failed: " + msg);
    }
}

int ConstanciaDb::insert_routine(
    const std::string& title,
    const std::string& time_hint,
    const std::string& weekdays,
    std::optional<int> sort_order
) {
    int order = 0;
    if (sort_order.has_value()) {
        order = *sort_order;
    } else {
        StmtGuard st(db_, "SELECT COALESCE(MAX(sort_order), -1) + 1 FROM routines");
        if (sqlite3_step(st.stmt) == SQLITE_ROW) {
            order = sqlite3_column_int(st.stmt, 0);
        }
    }

    StmtGuard ins(
        db_,
        "INSERT INTO routines (title, time_hint, weekdays, sort_order, archived, created_at) "
        "VALUES (?, ?, ?, ?, 0, ?)"
    );
    std::string now = now_iso_local();
    sqlite3_bind_text(ins.stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(ins.stmt, 2, time_hint.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(ins.stmt, 3, weekdays.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(ins.stmt, 4, order);
    sqlite3_bind_text(ins.stmt, 5, now.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(ins.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("insert_routine failed: ") + sqlite3_errmsg(db_));
    }
    return static_cast<int>(sqlite3_last_insert_rowid(db_));
}

std::vector<RoutineRow> ConstanciaDb::fetch_active_routines() const {
    StmtGuard st(
        db_,
        "SELECT id, title, time_hint, weekdays, sort_order, archived, created_at "
        "FROM routines WHERE archived = 0 ORDER BY sort_order ASC, id ASC"
    );
    std::vector<RoutineRow> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        RoutineRow r;
        r.id = sqlite3_column_int(st.stmt, 0);
        r.title = col_text(st.stmt, 1);
        r.time_hint = col_text(st.stmt, 2);
        r.weekdays = col_text(st.stmt, 3);
        r.sort_order = sqlite3_column_int(st.stmt, 4);
        r.archived = sqlite3_column_int(st.stmt, 5) != 0;
        r.created_at = col_text(st.stmt, 6);
        out.push_back(std::move(r));
    }
    return out;
}

void ConstanciaDb::archive_routine(int routine_id) {
    StmtGuard st(db_, "UPDATE routines SET archived = 1 WHERE id = ?");
    sqlite3_bind_int(st.stmt, 1, routine_id);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("archive_routine failed: ") + sqlite3_errmsg(db_));
    }
}

std::set<int> ConstanciaDb::fetch_routine_logs_for_date(const std::string& date_iso) const {
    StmtGuard st(db_, "SELECT routine_id FROM routine_logs WHERE log_date = ?");
    sqlite3_bind_text(st.stmt, 1, date_iso.c_str(), -1, SQLITE_TRANSIENT);
    std::set<int> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        out.insert(sqlite3_column_int(st.stmt, 0));
    }
    return out;
}

std::unordered_map<std::string, std::set<int>> ConstanciaDb::fetch_routine_logs_in_range(
    const std::string& start_iso,
    const std::string& end_iso
) const {
    StmtGuard st(
        db_,
        "SELECT log_date, routine_id FROM routine_logs WHERE log_date >= ? AND log_date <= ?"
    );
    sqlite3_bind_text(st.stmt, 1, start_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 2, end_iso.c_str(), -1, SQLITE_TRANSIENT);
    std::unordered_map<std::string, std::set<int>> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        out[col_text(st.stmt, 0)].insert(sqlite3_column_int(st.stmt, 1));
    }
    return out;
}

void ConstanciaDb::set_routine_log(int routine_id, const std::string& date_iso, bool done) {
    if (done) {
        StmtGuard st(
            db_,
            "INSERT OR IGNORE INTO routine_logs (routine_id, log_date, completed_at) VALUES (?, ?, ?)"
        );
        std::string now = now_iso_local();
        sqlite3_bind_int(st.stmt, 1, routine_id);
        sqlite3_bind_text(st.stmt, 2, date_iso.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st.stmt, 3, now.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st.stmt) != SQLITE_DONE) {
            throw std::runtime_error(std::string("set_routine_log insert failed: ") + sqlite3_errmsg(db_));
        }
    } else {
        StmtGuard st(db_, "DELETE FROM routine_logs WHERE routine_id = ? AND log_date = ?");
        sqlite3_bind_int(st.stmt, 1, routine_id);
        sqlite3_bind_text(st.stmt, 2, date_iso.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st.stmt) != SQLITE_DONE) {
            throw std::runtime_error(std::string("set_routine_log delete failed: ") + sqlite3_errmsg(db_));
        }
    }
}

bool ConstanciaDb::is_routine_done(int routine_id, const std::string& date_iso) const {
    StmtGuard st(db_, "SELECT 1 FROM routine_logs WHERE routine_id = ? AND log_date = ?");
    sqlite3_bind_int(st.stmt, 1, routine_id);
    sqlite3_bind_text(st.stmt, 2, date_iso.c_str(), -1, SQLITE_TRANSIENT);
    return sqlite3_step(st.stmt) == SQLITE_ROW;
}

int ConstanciaDb::insert_goal(const std::string& title, const std::string& target_date_iso) {
    StmtGuard st(
        db_,
        "INSERT INTO goals (title, target_date, done, completed_at, created_at) "
        "VALUES (?, ?, 0, NULL, ?)"
    );
    std::string now = now_iso_local();
    sqlite3_bind_text(st.stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 2, target_date_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 3, now.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("insert_goal failed: ") + sqlite3_errmsg(db_));
    }
    return static_cast<int>(sqlite3_last_insert_rowid(db_));
}

std::vector<GoalRow> ConstanciaDb::fetch_goals_for_date(const std::string& date_iso) const {
    StmtGuard st(
        db_,
        "SELECT id, title, target_date, done, completed_at, created_at "
        "FROM goals WHERE target_date = ? ORDER BY done ASC, id ASC"
    );
    sqlite3_bind_text(st.stmt, 1, date_iso.c_str(), -1, SQLITE_TRANSIENT);
    std::vector<GoalRow> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        GoalRow g;
        g.id = sqlite3_column_int(st.stmt, 0);
        g.title = col_text(st.stmt, 1);
        g.target_date = col_text(st.stmt, 2);
        g.done = sqlite3_column_int(st.stmt, 3) != 0;
        if (sqlite3_column_type(st.stmt, 4) != SQLITE_NULL) {
            g.completed_at = col_text(st.stmt, 4);
        }
        g.created_at = col_text(st.stmt, 5);
        out.push_back(std::move(g));
    }
    return out;
}

std::unordered_map<std::string, std::pair<int, int>> ConstanciaDb::fetch_goals_in_range(
    const std::string& start_iso,
    const std::string& end_iso
) const {
    StmtGuard st(
        db_,
        "SELECT target_date, "
        "       SUM(CASE WHEN done = 1 THEN 1 ELSE 0 END) AS done_count, "
        "       COUNT(*) AS total_count "
        "FROM goals "
        "WHERE target_date >= ? AND target_date <= ? "
        "GROUP BY target_date"
    );
    sqlite3_bind_text(st.stmt, 1, start_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 2, end_iso.c_str(), -1, SQLITE_TRANSIENT);
    std::unordered_map<std::string, std::pair<int, int>> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        out[col_text(st.stmt, 0)] = {
            sqlite3_column_int(st.stmt, 1),
            sqlite3_column_int(st.stmt, 2),
        };
    }
    return out;
}

bool ConstanciaDb::toggle_goal(int goal_id) {
    int cur_done = 0;
    {
        StmtGuard sel(db_, "SELECT done FROM goals WHERE id = ?");
        sqlite3_bind_int(sel.stmt, 1, goal_id);
        if (sqlite3_step(sel.stmt) != SQLITE_ROW) {
            throw std::out_of_range("Goal not found: " + std::to_string(goal_id));
        }
        cur_done = sqlite3_column_int(sel.stmt, 0);
    }
    int new_done = cur_done ? 0 : 1;
    StmtGuard upd(db_, "UPDATE goals SET done = ?, completed_at = ? WHERE id = ?");
    sqlite3_bind_int(upd.stmt, 1, new_done);
    if (new_done) {
        std::string now = now_iso_local();
        sqlite3_bind_text(upd.stmt, 2, now.c_str(), -1, SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_null(upd.stmt, 2);
    }
    sqlite3_bind_int(upd.stmt, 3, goal_id);
    if (sqlite3_step(upd.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("toggle_goal failed: ") + sqlite3_errmsg(db_));
    }
    return new_done != 0;
}

void ConstanciaDb::delete_goal(int goal_id) {
    StmtGuard st(db_, "DELETE FROM goals WHERE id = ?");
    sqlite3_bind_int(st.stmt, 1, goal_id);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("delete_goal failed: ") + sqlite3_errmsg(db_));
    }
}

int ConstanciaDb::count_pending_goals_for_date(const std::string& date_iso) const {
    StmtGuard st(db_, "SELECT COUNT(*) FROM goals WHERE target_date = ? AND done = 0");
    sqlite3_bind_text(st.stmt, 1, date_iso.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st.stmt) == SQLITE_ROW) {
        return sqlite3_column_int(st.stmt, 0);
    }
    return 0;
}

int ConstanciaDb::move_pending_goals(const std::string& from_date_iso, const std::string& to_date_iso) {
    StmtGuard st(db_, "UPDATE goals SET target_date = ? WHERE target_date = ? AND done = 0");
    sqlite3_bind_text(st.stmt, 1, to_date_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 2, from_date_iso.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("move_pending_goals failed: ") + sqlite3_errmsg(db_));
    }
    return sqlite3_changes(db_);
}

std::set<std::string> ConstanciaDb::fetch_active_dates_up_to(const std::string& end_iso) const {
    StmtGuard st(
        db_,
        "SELECT log_date AS d FROM routine_logs WHERE log_date <= ? "
        "UNION "
        "SELECT target_date AS d FROM goals WHERE done = 1 AND target_date <= ?"
    );
    sqlite3_bind_text(st.stmt, 1, end_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 2, end_iso.c_str(), -1, SQLITE_TRANSIENT);
    std::set<std::string> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        out.insert(col_text(st.stmt, 0));
    }
    return out;
}

bool ConstanciaDb::insert_pokedex_unlock(
    int streak_day,
    const std::string& pokemon_name,
    int dex_number,
    const std::string& tier,
    bool is_shiny,
    const std::string& unlocked_date_iso
) {
    StmtGuard st(
        db_,
        "INSERT OR IGNORE INTO pokedex_unlocks ("
        "    streak_day, pokemon_name, dex_number, tier, is_shiny, unlocked_date, unlocked_at"
        ") VALUES (?, ?, ?, ?, ?, ?, ?)"
    );
    std::string now = now_iso_local();
    sqlite3_bind_int(st.stmt, 1, streak_day);
    sqlite3_bind_text(st.stmt, 2, pokemon_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st.stmt, 3, dex_number);
    sqlite3_bind_text(st.stmt, 4, tier.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st.stmt, 5, is_shiny ? 1 : 0);
    sqlite3_bind_text(st.stmt, 6, unlocked_date_iso.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st.stmt, 7, now.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        throw std::runtime_error(std::string("insert_pokedex_unlock failed: ") + sqlite3_errmsg(db_));
    }
    return sqlite3_changes(db_) > 0;
}

std::vector<PokedexUnlockRow> ConstanciaDb::fetch_pokedex_unlocks() const {
    StmtGuard st(
        db_,
        "SELECT streak_day, pokemon_name, dex_number, tier, is_shiny, unlocked_date, unlocked_at "
        "FROM pokedex_unlocks ORDER BY streak_day ASC"
    );
    std::vector<PokedexUnlockRow> out;
    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        PokedexUnlockRow r;
        r.streak_day = sqlite3_column_int(st.stmt, 0);
        r.pokemon_name = col_text(st.stmt, 1);
        r.dex_number = sqlite3_column_int(st.stmt, 2);
        r.tier = col_text(st.stmt, 3);
        r.is_shiny = sqlite3_column_int(st.stmt, 4) != 0;
        r.unlocked_date = col_text(st.stmt, 5);
        r.unlocked_at = col_text(st.stmt, 6);
        out.push_back(std::move(r));
    }
    return out;
}

std::optional<PokedexUnlockRow> ConstanciaDb::fetch_pokedex_unlock_by_day(int streak_day) const {
    StmtGuard st(
        db_,
        "SELECT streak_day, pokemon_name, dex_number, tier, is_shiny, unlocked_date, unlocked_at "
        "FROM pokedex_unlocks WHERE streak_day = ?"
    );
    sqlite3_bind_int(st.stmt, 1, streak_day);
    if (sqlite3_step(st.stmt) == SQLITE_ROW) {
        PokedexUnlockRow r;
        r.streak_day = sqlite3_column_int(st.stmt, 0);
        r.pokemon_name = col_text(st.stmt, 1);
        r.dex_number = sqlite3_column_int(st.stmt, 2);
        r.tier = col_text(st.stmt, 3);
        r.is_shiny = sqlite3_column_int(st.stmt, 4) != 0;
        r.unlocked_date = col_text(st.stmt, 5);
        r.unlocked_at = col_text(st.stmt, 6);
        return r;
    }
    return std::nullopt;
}

} // namespace dw
