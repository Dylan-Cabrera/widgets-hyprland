export const WEEKDAY_LABELS = ['Lun', 'Mar', 'Mié', 'Jue', 'Vie', 'Sáb', 'Dom'];

const MONTH_NAMES = [
  'Enero',
  'Febrero',
  'Marzo',
  'Abril',
  'Mayo',
  'Junio',
  'Julio',
  'Agosto',
  'Septiembre',
  'Octubre',
  'Noviembre',
  'Diciembre',
];

const WEEKDAY_FULL_NAMES = [
  'Domingo',
  'Lunes',
  'Martes',
  'Miércoles',
  'Jueves',
  'Viernes',
  'Sábado',
];

function pad2(num) {
  return String(num).padStart(2, '0');
}

/**
 * Formats a Date into a local YYYY-MM-DD key (avoiding UTC midnight shifts).
 */
export function toDateKey(date) {
  const y = date.getFullYear();
  const m = pad2(date.getMonth() + 1);
  const d = pad2(date.getDate());
  return `${y}-${m}-${d}`;
}

/**
 * Returns today's local YYYY-MM-DD key.
 */
export function getTodayKey(now = new Date()) {
  return toDateKey(now);
}

/**
 * Parses a YYYY-MM-DD key strictly (rejects impossible dates like 2026-02-30).
 */
export function parseDateKey(key) {
  if (typeof key !== 'string') return null;
  const match = /^(\d{4})-(\d{2})-(\d{2})$/.exec(key);
  if (!match) return null;

  const year = Number(match[1]);
  const month = Number(match[2]) - 1;
  const day = Number(match[3]);

  const date = new Date(year, month, day);
  if (
    date.getFullYear() !== year ||
    date.getMonth() !== month ||
    date.getDate() !== day
  ) {
    return null;
  }

  return { year, month, day, date };
}

/**
 * Shifts (year, month) by delta months (month is 0-indexed: 0..11).
 */
export function shiftMonth(year, month, delta) {
  const totalMonths = year * 12 + month + delta;
  const nextYear = Math.floor(totalMonths / 12);
  const nextMonth = ((totalMonths % 12) + 12) % 12;
  return { year: nextYear, month: nextMonth };
}

/**
 * Builds a Monday-first 42-cell (6 weeks x 7 days) calendar grid for the given year & 0-indexed month.
 */
export function getMonthGrid(year, month) {
  const firstOfMonth = new Date(year, month, 1);
  // JS getDay(): 0=Sun..6=Sat -> Monday-first offset: 0=Mon..6=Sun
  const startOffset = (firstOfMonth.getDay() + 6) % 7;
  const gridStart = new Date(year, month, 1 - startOffset);

  const cells = [];
  for (let i = 0; i < 42; i += 1) {
    const cellDate = new Date(
      gridStart.getFullYear(),
      gridStart.getMonth(),
      gridStart.getDate() + i
    );
    cells.push({
      dateKey: toDateKey(cellDate),
      year: cellDate.getFullYear(),
      month: cellDate.getMonth(),
      day: cellDate.getDate(),
      isCurrentMonth: cellDate.getFullYear() === year && cellDate.getMonth() === month,
      weekdayIndex: i % 7,
    });
  }

  return cells;
}

/**
 * Formats month + year in Argentine Spanish, e.g. "Diciembre 2026".
 */
export function formatMonthYear(year, month) {
  const normalized = shiftMonth(year, month, 0);
  return `${MONTH_NAMES[normalized.month]} ${normalized.year}`;
}

/**
 * Formats a YYYY-MM-DD key as a readable Spanish date, e.g. "Miércoles 9 de diciembre".
 */
export function formatFullDate(dateKey) {
  const parsed = parseDateKey(dateKey);
  if (!parsed) return dateKey;
  const weekday = WEEKDAY_FULL_NAMES[parsed.date.getDay()];
  const monthLower = MONTH_NAMES[parsed.month].toLowerCase();
  return `${weekday} ${parsed.day} de ${monthLower}`;
}

/**
 * Validates optional 24-hour HH:MM string (empty string is allowed).
 */
export function isValidTimeString(value) {
  if (value === '' || value == null) return true;
  if (typeof value !== 'string') return false;
  return /^([01]\d|2[0-3]):([0-5]\d)$/.test(value);
}

/**
 * Sorts a day's events: timed events ascending by HH:MM first, then untimed events, tie-broken by createdAt.
 */
export function sortEventsForDay(events) {
  return [...events].sort((a, b) => {
    const aHasTime = Boolean(a.time);
    const bHasTime = Boolean(b.time);
    if (aHasTime && bHasTime && a.time !== b.time) {
      return a.time.localeCompare(b.time);
    }
    if (aHasTime !== bHasTime) {
      return aHasTime ? -1 : 1;
    }
    return (a.createdAt || 0) - (b.createdAt || 0);
  });
}
