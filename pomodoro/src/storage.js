import { DEFAULT_SETTINGS, sanitizeSettings } from './pomodoro.js';
import { isValidTimeString, parseDateKey } from './calendar.js';

export const STORAGE_KEY = 'cal_pomodoro_v1';
export const STORAGE_VERSION = 1;

const ALLOWED_COLORS = new Set(['coral', 'emerald', 'indigo', 'amber', 'sky']);

export function createMemoryStorage() {
  const store = new Map();
  return {
    getItem(key) {
      return store.has(key) ? store.get(key) : null;
    },
    setItem(key, value) {
      store.set(key, String(value));
    },
    removeItem(key) {
      store.delete(key);
    },
  };
}

export function getDefaultStorage() {
  try {
    if (typeof globalThis !== 'undefined' && globalThis.localStorage) {
      const testKey = '__cal_pomo_probe__';
      globalThis.localStorage.setItem(testKey, '1');
      globalThis.localStorage.removeItem(testKey);
      return globalThis.localStorage;
    }
  } catch {
    // Fall back to in-memory storage when localStorage is unavailable
  }
  return createMemoryStorage();
}

export function createDefaultData() {
  return {
    version: STORAGE_VERSION,
    theme: 'dark',
    events: [],
    pomodoroLogs: [],
    settings: { ...DEFAULT_SETTINGS },
    timer: null,
  };
}

function sanitizeEvent(raw) {
  if (!raw || typeof raw !== 'object') return null;
  if (typeof raw.id !== 'string' || !raw.id.trim()) return null;
  if (typeof raw.title !== 'string' || !raw.title.trim()) return null;
  if (!parseDateKey(raw.dateKey)) return null;

  const time = typeof raw.time === 'string' && isValidTimeString(raw.time) ? raw.time : '';
  const color = ALLOWED_COLORS.has(raw.color) ? raw.color : 'coral';

  return {
    id: raw.id,
    dateKey: raw.dateKey,
    title: raw.title.trim().slice(0, 120),
    time,
    color,
    done: Boolean(raw.done),
    pomodorosCompleted: Number.isInteger(raw.pomodorosCompleted) && raw.pomodorosCompleted >= 0
      ? raw.pomodorosCompleted
      : 0,
    createdAt: typeof raw.createdAt === 'number' && Number.isFinite(raw.createdAt) ? raw.createdAt : Date.now(),
  };
}

function sanitizeLog(raw) {
  if (!raw || typeof raw !== 'object') return null;
  if (typeof raw.id !== 'string' || !raw.id.trim()) return null;
  if (!parseDateKey(raw.dateKey)) return null;

  const durationMinutes = Number(raw.durationMinutes);
  if (!Number.isFinite(durationMinutes) || durationMinutes <= 0) return null;

  return {
    id: raw.id,
    dateKey: raw.dateKey,
    durationMinutes: Math.min(180, Math.max(1, Math.round(durationMinutes))),
    completedAt: typeof raw.completedAt === 'number' && Number.isFinite(raw.completedAt)
      ? raw.completedAt
      : Date.now(),
    eventId: typeof raw.eventId === 'string' ? raw.eventId : null,
    eventTitle: typeof raw.eventTitle === 'string' ? raw.eventTitle.slice(0, 120) : '',
  };
}

export function loadState(storage = getDefaultStorage()) {
  try {
    const raw = storage.getItem(STORAGE_KEY);
    if (!raw) return createDefaultData();

    const parsed = JSON.parse(raw);
    if (!parsed || typeof parsed !== 'object') {
      return createDefaultData();
    }

    const events = Array.isArray(parsed.events)
      ? parsed.events.map(sanitizeEvent).filter(Boolean)
      : [];
    const pomodoroLogs = Array.isArray(parsed.pomodoroLogs)
      ? parsed.pomodoroLogs.map(sanitizeLog).filter(Boolean)
      : [];
    const theme = parsed.theme === 'light' ? 'light' : 'dark';
    const settings = sanitizeSettings(parsed.settings);
    const timer = parsed.timer && typeof parsed.timer === 'object' ? parsed.timer : null;

    return {
      version: STORAGE_VERSION,
      theme,
      events,
      pomodoroLogs,
      settings,
      timer,
    };
  } catch {
    return createDefaultData();
  }
}

export function saveState(state, storage = getDefaultStorage()) {
  try {
    const payload = {
      version: STORAGE_VERSION,
      theme: state.theme === 'light' ? 'light' : 'dark',
      events: Array.isArray(state.events) ? state.events : [],
      pomodoroLogs: Array.isArray(state.pomodoroLogs) ? state.pomodoroLogs : [],
      settings: sanitizeSettings(state.settings),
      timer: state.timer || null,
    };
    storage.setItem(STORAGE_KEY, JSON.stringify(payload));
    return { ok: true };
  } catch (error) {
    return { ok: false, error };
  }
}
