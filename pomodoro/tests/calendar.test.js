import test from 'node:test';
import assert from 'node:assert/strict';
import {
  WEEKDAY_LABELS,
  toDateKey,
  parseDateKey,
  shiftMonth,
  getMonthGrid,
  formatMonthYear,
  formatFullDate,
  isValidTimeString,
  sortEventsForDay,
} from '../src/calendar.js';

test('WEEKDAY_LABELS starts on Monday (Lun) and ends on Sunday (Dom)', () => {
  assert.equal(WEEKDAY_LABELS.length, 7);
  assert.equal(WEEKDAY_LABELS[0], 'Lun');
  assert.equal(WEEKDAY_LABELS[6], 'Dom');
});

test('toDateKey uses local date components without UTC midnight shift', () => {
  const localLateNight = new Date(2026, 11, 9, 23, 55, 0);
  assert.equal(toDateKey(localLateNight), '2026-12-09');

  const localEarlyMorning = new Date(2026, 0, 1, 0, 5, 0);
  assert.equal(toDateKey(localEarlyMorning), '2026-01-01');
});

test('parseDateKey parses valid dates and rejects impossible dates', () => {
  const valid = parseDateKey('2024-02-29'); // leap year
  assert.ok(valid);
  assert.equal(valid.year, 2024);
  assert.equal(valid.month, 1);
  assert.equal(valid.day, 29);

  assert.equal(parseDateKey('2026-02-29'), null); // non-leap year
  assert.equal(parseDateKey('2026-02-30'), null);
  assert.equal(parseDateKey('2026-13-01'), null);
  assert.equal(parseDateKey('not-a-date'), null);
});

test('shiftMonth handles year rollovers forwards and backwards', () => {
  assert.deepEqual(shiftMonth(2026, 11, 1), { year: 2027, month: 0 });
  assert.deepEqual(shiftMonth(2026, 0, -1), { year: 2025, month: 11 });
  assert.deepEqual(shiftMonth(2026, 5, -18), { year: 2024, month: 11 });
});

test('getMonthGrid always returns 42 Monday-first cells and handles leap February', () => {
  // Dec 2026: Dec 1 is Tuesday -> grid starts on Monday Nov 30
  const dec2026 = getMonthGrid(2026, 11);
  assert.equal(dec2026.length, 42);
  assert.equal(dec2026[0].dateKey, '2026-11-30');
  assert.equal(dec2026[0].isCurrentMonth, false);
  assert.equal(dec2026[1].dateKey, '2026-12-01');
  assert.equal(dec2026[1].isCurrentMonth, true);

  // Feb 2024 (leap year) includes Feb 29
  const feb2024 = getMonthGrid(2024, 1);
  assert.equal(feb2024.length, 42);
  const leapDay = feb2024.find((c) => c.dateKey === '2024-02-29');
  assert.ok(leapDay);
  assert.equal(leapDay.isCurrentMonth, true);

  // Feb 2026 (non-leap year) does not include Feb 29
  const feb2026 = getMonthGrid(2026, 1);
  assert.equal(feb2026.find((c) => c.dateKey === '2026-02-29'), undefined);
});

test('formatMonthYear and formatFullDate format in Spanish', () => {
  assert.equal(formatMonthYear(2026, 11), 'Diciembre 2026');
  assert.equal(formatFullDate('2026-12-09'), 'Miércoles 9 de diciembre');
});

test('isValidTimeString validates 24-hour HH:MM', () => {
  assert.equal(isValidTimeString(''), true);
  assert.equal(isValidTimeString('00:00'), true);
  assert.equal(isValidTimeString('23:59'), true);
  assert.equal(isValidTimeString('24:00'), false);
  assert.equal(isValidTimeString('9:30'), false);
  assert.equal(isValidTimeString('12:60'), false);
});

test('sortEventsForDay places timed events first in ascending order, then untimed by createdAt', () => {
  const input = [
    { id: 'u2', title: 'Untimed late', time: '', createdAt: 200 },
    { id: 't2', title: 'Afternoon', time: '15:30', createdAt: 10 },
    { id: 'u1', title: 'Untimed early', time: '', createdAt: 100 },
    { id: 't1', title: 'Morning', time: '09:00', createdAt: 50 },
  ];
  const sorted = sortEventsForDay(input);
  assert.deepEqual(
    sorted.map((e) => e.id),
    ['t1', 't2', 'u1', 'u2']
  );
});
