#pragma once

namespace dw {

// Unified dark translucent glass CSS for all 3 cards (Constancia, Pomodoro, Rincón).
// Card-specific overrides (.pomo-card / .constancia-card / .rincon-card) prevent
// selector collisions when all 3 windows share a single GtkCssProvider.
inline constexpr const char* UNIFIED_CSS = R"CSS(
/* Shared window transparency & brand */
window.constancia-window,
window.pomo-window,
window.rincon-window {
    background-color: transparent;
}

.constancia-card,
.pomo-card,
.rincon-card {
    background-color: rgba(20, 22, 30, 0.88);
    border-radius: 16px;
    border: 1px solid rgba(255, 255, 255, 0.10);
    color: #e8ecf5;
    padding: 14px 16px;
}

.brand-label {
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1.5px;
    color: rgba(186, 198, 224, 0.65);
}

/* ==================== CONSTANCIA + POKÉDEX ==================== */

.date-title {
    font-size: 19px;
    font-weight: 700;
    color: #f4f7ff;
}

.streak-pill {
    background-color: rgba(255, 166, 77, 0.16);
    border: 1px solid rgba(255, 166, 77, 0.35);
    border-radius: 999px;
    padding: 3px 10px;
    font-size: 12px;
    font-weight: 700;
    color: #ffbe76;
}

.streak-pill.streak-zero {
    background-color: rgba(255, 255, 255, 0.06);
    border-color: rgba(255, 255, 255, 0.10);
    color: rgba(200, 210, 230, 0.65);
}

.today-btn {
    background-color: rgba(116, 185, 255, 0.16);
    border: 1px solid rgba(116, 185, 255, 0.35);
    border-radius: 999px;
    padding: 2px 10px;
    font-size: 11px;
    font-weight: 600;
    color: #8cc8ff;
    min-height: 0;
}

.today-btn:hover {
    background-color: rgba(116, 185, 255, 0.28);
}

.progress-counter {
    font-size: 12px;
    font-weight: 600;
    color: rgba(200, 212, 235, 0.8);
}

progressbar.constancia-progress trough {
    min-height: 6px;
    border-radius: 999px;
    background-color: rgba(255, 255, 255, 0.08);
}

progressbar.constancia-progress progress {
    min-height: 6px;
    border-radius: 999px;
    background-color: #6ce5b1;
}

.tab-bar {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.07);
    border-radius: 10px;
    padding: 3px;
}

.tab-btn {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 7px;
    padding: 4px 10px;
    min-height: 24px;
    font-size: 12px;
    font-weight: 600;
    color: rgba(196, 208, 232, 0.68);
}

.tab-btn:hover {
    color: #eaf0fc;
    background-color: rgba(255, 255, 255, 0.05);
}

.tab-btn.is-active {
    background-color: rgba(116, 185, 255, 0.20);
    border-color: rgba(116, 185, 255, 0.42);
    color: #e8f4ff;
    font-weight: 700;
}

.companion-card {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 12px;
    padding: 6px 10px;
}

.companion-card:hover {
    background-color: rgba(255, 255, 255, 0.08);
    border-color: rgba(116, 185, 255, 0.35);
}

.companion-title {
    font-size: 13px;
    font-weight: 700;
    color: #f0f4ff;
}

.companion-sub {
    font-size: 11px;
    color: rgba(192, 206, 232, 0.72);
}

.companion-chevron {
    font-size: 18px;
    font-weight: 700;
    color: rgba(192, 206, 232, 0.50);
}

.unlock-banner {
    border-radius: 12px;
    padding: 8px 10px;
    background-color: rgba(108, 229, 177, 0.13);
    border: 1px solid rgba(108, 229, 177, 0.45);
}

.unlock-banner.tier-semi-legendary {
    background-color: rgba(255, 196, 86, 0.15);
    border-color: rgba(255, 196, 86, 0.55);
}

.unlock-banner.tier-legendary {
    background-color: rgba(182, 130, 255, 0.18);
    border-color: rgba(182, 130, 255, 0.62);
}

.unlock-headline {
    font-size: 11.5px;
    font-weight: 700;
    color: #9bf5ce;
}

.unlock-banner.tier-semi-legendary .unlock-headline {
    color: #ffd882;
}

.unlock-banner.tier-legendary .unlock-headline {
    color: #dfc2ff;
}

.unlock-sub {
    font-size: 13px;
    font-weight: 700;
    color: #ffffff;
}

.unlock-view-btn {
    background-color: rgba(255, 255, 255, 0.14);
    border: 1px solid rgba(255, 255, 255, 0.25);
    border-radius: 7px;
    padding: 2px 9px;
    min-height: 22px;
    font-size: 11px;
    font-weight: 700;
    color: #ffffff;
}

.unlock-view-btn:hover {
    background-color: rgba(255, 255, 255, 0.24);
}

.pokedex-stat-pill {
    background-color: rgba(255, 255, 255, 0.05);
    border: 1px solid rgba(255, 255, 255, 0.09);
    border-radius: 999px;
    padding: 3px 9px;
    font-size: 11px;
    font-weight: 700;
    color: #dce4f5;
}

.pokedex-stat-pill.tier-semi-legendary {
    background-color: rgba(255, 196, 86, 0.12);
    border-color: rgba(255, 196, 86, 0.34);
    color: #ffd67e;
}

.pokedex-stat-pill.tier-legendary {
    background-color: rgba(182, 130, 255, 0.14);
    border-color: rgba(182, 130, 255, 0.38);
    color: #dab8ff;
}

.pokedex-stat-pill.pill-shiny {
    background-color: rgba(255, 224, 102, 0.13);
    border-color: rgba(255, 224, 102, 0.35);
    color: #ffe885;
}

.pokedex-showcase {
    background-color: rgba(255, 255, 255, 0.045);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 12px;
    padding: 10px 12px;
}

.pokedex-showcase.tier-semi-legendary {
    background-color: rgba(255, 196, 86, 0.09);
    border-color: rgba(255, 196, 86, 0.42);
}

.pokedex-showcase.tier-legendary {
    background-color: rgba(182, 130, 255, 0.11);
    border-color: rgba(182, 130, 255, 0.48);
}

.showcase-title {
    font-size: 15px;
    font-weight: 700;
    color: #f6f8ff;
}

.showcase-meta {
    font-size: 11.5px;
    color: rgba(195, 208, 232, 0.78);
}

.tier-pill {
    border-radius: 999px;
    padding: 1px 8px;
    font-size: 10.5px;
    font-weight: 700;
    background-color: rgba(108, 229, 177, 0.14);
    border: 1px solid rgba(108, 229, 177, 0.35);
    color: #8bf2c4;
}

.tier-pill.tier-semi-legendary {
    background-color: rgba(255, 196, 86, 0.16);
    border-color: rgba(255, 196, 86, 0.45);
    color: #ffd67e;
}

.tier-pill.tier-legendary {
    background-color: rgba(182, 130, 255, 0.18);
    border-color: rgba(182, 130, 255, 0.50);
    color: #debfff;
}

.tier-pill.pill-shiny {
    background-color: rgba(255, 224, 102, 0.18);
    border-color: rgba(255, 224, 102, 0.48);
    color: #ffec99;
}

.pokedex-cell {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 10px;
    padding: 6px;
}

.pokedex-cell:hover {
    background-color: rgba(255, 255, 255, 0.085);
}

.pokedex-cell.is-locked {
    background-color: rgba(255, 255, 255, 0.02);
    border-color: rgba(255, 255, 255, 0.05);
}

.pokedex-cell.tier-semi-legendary {
    border-color: rgba(255, 196, 86, 0.35);
}

.pokedex-cell.tier-legendary {
    border-color: rgba(182, 130, 255, 0.42);
}

.pokedex-cell.is-selected {
    background-color: rgba(116, 185, 255, 0.18);
    border-color: rgba(116, 185, 255, 0.80);
}

.cell-day-label {
    font-size: 10px;
    font-weight: 700;
    color: rgba(186, 200, 226, 0.65);
}

.cell-marker {
    font-size: 10px;
    color: #ffd67e;
}

.pokedex-cell.tier-legendary .cell-marker {
    color: #dab8ff;
}

.cell-name-label {
    font-size: 11px;
    font-weight: 600;
    color: #e4eaf8;
}

.pokedex-cell.is-locked .cell-name-label {
    color: rgba(176, 190, 214, 0.50);
}

.section-header {
    font-size: 12px;
    font-weight: 700;
    letter-spacing: 0.4px;
    color: rgba(196, 208, 232, 0.85);
}

.constancia-card .icon-btn {
    background-color: rgba(255, 255, 255, 0.06);
    border: 1px solid rgba(255, 255, 255, 0.08);
    border-radius: 8px;
    padding: 2px 8px;
    min-height: 24px;
    min-width: 24px;
    color: #dbe4f8;
    font-weight: 700;
}

.constancia-card .icon-btn:hover {
    background-color: rgba(255, 255, 255, 0.14);
}

.item-row {
    background-color: rgba(255, 255, 255, 0.035);
    border: 1px solid rgba(255, 255, 255, 0.05);
    border-radius: 10px;
    padding: 6px 8px;
}

.item-row:hover {
    background-color: rgba(255, 255, 255, 0.065);
}

.item-title {
    font-size: 13px;
    color: #edf1fa;
}

.item-title.done {
    color: rgba(180, 192, 214, 0.50);
    text-decoration-line: line-through;
}

.time-pill {
    font-size: 11px;
    font-weight: 600;
    color: #8cc8ff;
    background-color: rgba(116, 185, 255, 0.12);
    border-radius: 6px;
    padding: 1px 6px;
}

.row-delete-btn {
    background: transparent;
    border: none;
    color: rgba(185, 195, 215, 0.45);
    padding: 0 4px;
    min-height: 20px;
    min-width: 20px;
    font-size: 13px;
}

.row-delete-btn:hover {
    color: #ff7675;
    background-color: rgba(255, 118, 117, 0.12);
    border-radius: 6px;
}

.muted-hint {
    font-size: 12px;
    color: rgba(185, 196, 218, 0.62);
}

.empty-box {
    background-color: rgba(255, 255, 255, 0.03);
    border: 1px dashed rgba(255, 255, 255, 0.12);
    border-radius: 10px;
    padding: 12px;
}

.starter-btn {
    background-color: rgba(108, 229, 177, 0.16);
    border: 1px solid rgba(108, 229, 177, 0.38);
    border-radius: 8px;
    padding: 6px 12px;
    color: #7ef0bf;
    font-size: 12px;
    font-weight: 600;
}

.starter-btn:hover {
    background-color: rgba(108, 229, 177, 0.26);
}

.carryover-banner {
    background-color: rgba(255, 190, 118, 0.12);
    border: 1px solid rgba(255, 190, 118, 0.30);
    border-radius: 10px;
    padding: 8px 10px;
}

.carryover-label {
    font-size: 12px;
    color: #ffd39b;
}

.carryover-btn {
    background-color: rgba(255, 190, 118, 0.22);
    border: 1px solid rgba(255, 190, 118, 0.40);
    border-radius: 7px;
    padding: 3px 9px;
    font-size: 11px;
    font-weight: 700;
    color: #ffe3bc;
    min-height: 0;
}

.carryover-btn:hover {
    background-color: rgba(255, 190, 118, 0.34);
}

.creator-box {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.09);
    border-radius: 10px;
    padding: 10px;
}

entry.constancia-entry {
    background-color: rgba(10, 12, 18, 0.72);
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 8px;
    color: #f0f4ff;
    padding: 5px 9px;
    font-size: 12.5px;
    min-height: 28px;
}

entry.constancia-entry:focus-within {
    border-color: rgba(116, 185, 255, 0.65);
}

.weekday-pill {
    background-color: rgba(255, 255, 255, 0.05);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 6px;
    padding: 2px 0;
    min-width: 28px;
    min-height: 24px;
    font-size: 11px;
    font-weight: 700;
    color: rgba(200, 210, 230, 0.65);
}

.weekday-pill:checked {
    background-color: rgba(108, 229, 177, 0.22);
    border-color: rgba(108, 229, 177, 0.55);
    color: #8ff5c8;
}

.save-btn {
    background-color: rgba(116, 185, 255, 0.22);
    border: 1px solid rgba(116, 185, 255, 0.45);
    border-radius: 8px;
    padding: 4px 10px;
    font-size: 12px;
    font-weight: 600;
    color: #b4dcff;
    min-height: 28px;
}

.save-btn:hover {
    background-color: rgba(116, 185, 255, 0.34);
}

.section-divider {
    background-color: rgba(255, 255, 255, 0.08);
    min-height: 1px;
}

.calendar-month-label {
    font-size: 12.5px;
    font-weight: 700;
    color: #e6ecf8;
}

.calendar-wd-header {
    font-size: 10.5px;
    font-weight: 700;
    color: rgba(180, 194, 220, 0.55);
}

.cal-day-btn {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 8px;
    padding: 2px 0;
    min-width: 34px;
    min-height: 28px;
    color: #dce4f5;
    font-size: 11.5px;
}

.cal-day-btn:hover {
    background-color: rgba(255, 255, 255, 0.08);
}

.cal-day-btn.is-today {
    border-color: rgba(116, 185, 255, 0.65);
    font-weight: 700;
    color: #9dd1ff;
}

.cal-day-btn.is-selected {
    background-color: rgba(116, 185, 255, 0.24);
    border-color: rgba(116, 185, 255, 0.85);
    color: #ffffff;
    font-weight: 700;
}

.cal-dot {
    min-width: 5px;
    min-height: 5px;
    border-radius: 999px;
    background-color: transparent;
}

.cal-dot.status-partial {
    background-color: #ffbe76;
}

.cal-dot.status-complete {
    background-color: #6ce5b1;
}

/* ==================== POMODORO STUDIO ==================== */

.pomo-badge {
    background-color: rgba(255, 107, 107, 0.16);
    border: 1px solid rgba(255, 107, 107, 0.35);
    border-radius: 999px;
    padding: 2px 10px;
    font-size: 11px;
    font-weight: 700;
    color: #ff9f9f;
}

.phase-bar {
    background-color: rgba(255, 255, 255, 0.04);
    border-radius: 10px;
    padding: 3px;
}

button.phase-btn {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 4px 8px;
    font-size: 11px;
    font-weight: 600;
    color: rgba(200, 212, 235, 0.65);
    min-height: 0;
}

button.phase-btn:hover {
    color: #f4f7ff;
    background-color: rgba(255, 255, 255, 0.06);
}

button.phase-btn.active-focus {
    background-color: rgba(255, 107, 107, 0.22);
    color: #ff9b9b;
}

button.phase-btn.active-short {
    background-color: rgba(108, 229, 177, 0.20);
    color: #7ef0bf;
}

button.phase-btn.active-long {
    background-color: rgba(116, 185, 255, 0.22);
    color: #93ccff;
}

button.primary-btn {
    background-color: rgba(255, 107, 107, 0.24);
    border: 1px solid rgba(255, 107, 107, 0.45);
    border-radius: 10px;
    padding: 7px 18px;
    font-size: 13px;
    font-weight: 700;
    color: #ffe2e2;
    min-height: 0;
}

button.primary-btn:hover {
    background-color: rgba(255, 107, 107, 0.36);
}

button.primary-btn.mode-short {
    background-color: rgba(108, 229, 177, 0.22);
    border-color: rgba(108, 229, 177, 0.45);
    color: #d8ffef;
}

button.primary-btn.mode-long {
    background-color: rgba(116, 185, 255, 0.22);
    border-color: rgba(116, 185, 255, 0.45);
    color: #dceeff;
}

.pomo-card button.icon-btn {
    background-color: rgba(255, 255, 255, 0.06);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
    color: rgba(220, 228, 245, 0.85);
    min-height: 0;
}

.pomo-card button.icon-btn:hover {
    background-color: rgba(255, 255, 255, 0.13);
}

entry.task-entry {
    background-color: rgba(255, 255, 255, 0.05);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 6px 10px;
    font-size: 12px;
    color: #eef2fb;
    min-height: 0;
}

entry.task-entry:focus-within {
    border-color: rgba(116, 185, 255, 0.45);
}

.cycle-label {
    font-size: 11px;
    color: rgba(186, 198, 224, 0.72);
}

/* ==================== RINCÓN ==================== */

.plant-pill {
    background-color: rgba(108, 229, 177, 0.14);
    border: 1px solid rgba(108, 229, 177, 0.30);
    border-radius: 999px;
    padding: 2px 9px;
    font-size: 11px;
    font-weight: 600;
    color: #8bf0c4;
}

.sky-bar {
    background-color: rgba(255, 255, 255, 0.04);
    border-radius: 10px;
    padding: 3px;
}

button.sky-btn {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 4px 6px;
    font-size: 11px;
    font-weight: 600;
    color: rgba(200, 212, 235, 0.65);
    min-height: 0;
}

button.sky-btn:hover {
    color: #f4f7ff;
    background-color: rgba(255, 255, 255, 0.06);
}

button.sky-btn.active {
    background-color: rgba(116, 185, 255, 0.20);
    color: #9dd0ff;
}

button.action-btn {
    background-color: rgba(255, 255, 255, 0.06);
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 5px 10px;
    font-size: 11px;
    font-weight: 600;
    color: #dce4f5;
    min-height: 0;
}

button.action-btn:hover {
    background-color: rgba(255, 255, 255, 0.13);
}

button.action-btn.recreo-on {
    background-color: rgba(108, 229, 177, 0.20);
    border-color: rgba(108, 229, 177, 0.42);
    color: #b7ffdf;
}

.note-box {
    background-color: rgba(255, 255, 255, 0.04);
    border: 1px solid rgba(255, 255, 255, 0.07);
    border-radius: 10px;
    padding: 8px 10px;
    font-size: 11px;
    color: rgba(220, 230, 248, 0.86);
}

.breath-label {
    font-size: 12px;
    font-weight: 700;
    color: #8bf0c4;
}
)CSS";

} // namespace dw
