import test from 'node:test';
import assert from 'node:assert/strict';
import {
  STORAGE_KEY,
  createMemoryStorage,
  createDefaultData,
  loadState,
  saveState,
} from '../src/storage.js';

test('loadState returns clean defaults when storage is empty', () => {
  const storage = createMemoryStorage();
  const data = loadState(storage);
  assert.equal(data.theme, 'dark');
  assert.deepEqual(data.events, []);
  assert.deepEqual(data.pomodoroLogs, []);
  assert.equal(data.settings.focusMinutes, 25);
});

test('saveState and loadState round-trip valid events, logs, theme, and settings', () => {
  const storage = createMemoryStorage();
  const initial = {
    theme: 'light',
    events: [
      {
        id: 'e1',
        dateKey: '2026-12-09',
        title: 'Terminar TP',
        time: '10:00',
        color: 'coral',
        done: false,
        pomodorosCompleted: 2,
        createdAt: 1700000000000,
      },
    ],
    pomodoroLogs: [
      {
        id: 'l1',
        dateKey: '2026-12-09',
        durationMinutes: 25,
        completedAt: 1700000001500,
        eventId: 'e1',
        eventTitle: 'Terminar TP',
      },
    ],
    settings: {
      focusMinutes: 30,
      shortBreakMinutes: 5,
      longBreakMinutes: 20,
      cyclesBeforeLongBreak: 4,
      autoStartNext: true,
      soundEnabled: false,
      notificationsEnabled: false,
    },
    timer: {
      mode: 'focus',
      status: 'paused',
      durationMs: 30 * 60_000,
      remainingMs: 12 * 60_000,
      targetEndTime: null,
      completedFocusInCycle: 1,
      pinnedEventId: 'e1',
    },
  };

  const result = saveState(initial, storage);
  assert.equal(result.ok, true);

  const loaded = loadState(storage);
  assert.equal(loaded.theme, 'light');
  assert.equal(loaded.events.length, 1);
  assert.equal(loaded.events[0].title, 'Terminar TP');
  assert.equal(loaded.events[0].pomodorosCompleted, 2);
  assert.equal(loaded.pomodoroLogs.length, 1);
  assert.equal(loaded.settings.focusMinutes, 30);
  assert.equal(loaded.timer.pinnedEventId, 'e1');
});

test('loadState recovers gracefully from corrupted JSON and drops malformed entries', () => {
  const storage = createMemoryStorage();
  storage.setItem(STORAGE_KEY, '{corrupted json');
  const recovered = loadState(storage);
  assert.deepEqual(recovered, createDefaultData());

  storage.setItem(
    STORAGE_KEY,
    JSON.stringify({
      theme: 'neon-invalid',
      events: [
        { id: 'bad1', dateKey: '2026-02-30', title: 'Impossible date' },
        { id: 'ok1', dateKey: '2026-12-09', title: 'Valid event', time: '99:99', color: 'unknown' },
      ],
      pomodoroLogs: [
        { id: 'badlog', dateKey: '2026-12-09', durationMinutes: -5 },
        { id: 'oklog', dateKey: '2026-12-09', durationMinutes: 25 },
      ],
    })
  );

  const sanitized = loadState(storage);
  assert.equal(sanitized.theme, 'dark');
  assert.equal(sanitized.events.length, 1);
  assert.equal(sanitized.events[0].id, 'ok1');
  assert.equal(sanitized.events[0].time, '');
  assert.equal(sanitized.events[0].color, 'coral');
  assert.equal(sanitized.pomodoroLogs.length, 1);
  assert.equal(sanitized.pomodoroLogs[0].id, 'oklog');
});

test('saveState returns ok:false instead of throwing when storage quota is exceeded', () => {
  const failingStorage = {
    getItem() {
      return null;
    },
    setItem() {
      throw new Error('QuotaExceededError');
    },
  };

  const res = saveState(createDefaultData(), failingStorage);
  assert.equal(res.ok, false);
  assert.ok(res.error);
});
