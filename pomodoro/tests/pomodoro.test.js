import test from 'node:test';
import assert from 'node:assert/strict';
import {
  MODES,
  DEFAULT_SETTINGS,
  sanitizeSettings,
  createPomodoroState,
  startTimer,
  pauseTimer,
  resetTimer,
  switchMode,
  completePhase,
  tickTimer,
  hydrateTimerState,
  applySettingsToTimer,
  formatTime,
  getProgress,
} from '../src/pomodoro.js';

test('sanitizeSettings clamps durations to 1..90 minutes and falls back on invalid input', () => {
  const sanitized = sanitizeSettings({
    focusMinutes: 150,
    shortBreakMinutes: 0,
    longBreakMinutes: 'abc',
    cyclesBeforeLongBreak: 4,
    autoStartNext: true,
    soundEnabled: false,
  });

  assert.equal(sanitized.focusMinutes, 90);
  assert.equal(sanitized.shortBreakMinutes, 1);
  assert.equal(sanitized.longBreakMinutes, DEFAULT_SETTINGS.longBreakMinutes);
  assert.equal(sanitized.autoStartNext, true);
  assert.equal(sanitized.soundEnabled, false);
});

test('wall-clock ticking stays accurate regardless of tick intervals', () => {
  const t0 = 1_700_000_000_000;
  let state = createPomodoroState({ focusMinutes: 25 });
  state = startTimer(state, t0);
  assert.equal(state.status, 'running');
  assert.equal(state.targetEndTime, t0 + 25 * 60_000);

  // Simulate background tab throttling: 7 minutes pass in one jump
  const tick1 = tickTimer(state, DEFAULT_SETTINGS, t0 + 7 * 60_000);
  assert.equal(tick1.completedSession, null);
  assert.equal(tick1.state.remainingMs, 18 * 60_000);
  assert.equal(formatTime(tick1.state.remainingMs), '18:00');

  // Pause and resume preserves remaining time
  const paused = pauseTimer(tick1.state, t0 + 7 * 60_000 + 30_000);
  assert.equal(paused.status, 'paused');
  assert.equal(paused.remainingMs, 17 * 60_000 + 30_000);

  const resumed = startTimer(paused, t0 + 10 * 60_000);
  assert.equal(resumed.status, 'running');
  assert.equal(resumed.targetEndTime, t0 + 10 * 60_000 + 17 * 60_000 + 30_000);
});

test('4-session Pomodoro cycle transitions Focus -> Short Break -> ... -> Long Break -> Focus', () => {
  const settings = { ...DEFAULT_SETTINGS, cyclesBeforeLongBreak: 4, autoStartNext: false };
  let state = createPomodoroState(settings, { pinnedEventId: 'ev-1' });
  const now = 1_700_000_000_000;

  // Sessions 1, 2, 3 -> shortBreak
  for (let i = 1; i <= 3; i += 1) {
    const resFocus = completePhase(state, settings, now + i * 1000, { skipped: false });
    assert.ok(resFocus.completedSession);
    assert.equal(resFocus.completedSession.eventId, 'ev-1');
    assert.equal(resFocus.state.mode, MODES.shortBreak);
    assert.equal(resFocus.state.completedFocusInCycle, i);

    const resBreak = completePhase(resFocus.state, settings, now + i * 1000 + 500, { skipped: false });
    assert.equal(resBreak.completedSession, null);
    assert.equal(resBreak.state.mode, MODES.focus);
    assert.equal(resBreak.state.completedFocusInCycle, i);
    state = resBreak.state;
  }

  // Session 4 -> longBreak
  const resFourth = completePhase(state, settings, now + 5000, { skipped: false });
  assert.ok(resFourth.completedSession);
  assert.equal(resFourth.state.mode, MODES.longBreak);
  assert.equal(resFourth.state.completedFocusInCycle, 4);

  // Completing longBreak resets cycle counter to 0 and returns to Focus
  const resLongBreak = completePhase(resFourth.state, settings, now + 6000, { skipped: false });
  assert.equal(resLongBreak.state.mode, MODES.focus);
  assert.equal(resLongBreak.state.completedFocusInCycle, 0);
});

test('skipping a focus phase does not log a completed session and does not auto-start', () => {
  const settings = { ...DEFAULT_SETTINGS, autoStartNext: true };
  const state = createPomodoroState(settings);
  const res = completePhase(state, settings, 1_700_000_000_000, { skipped: true });
  assert.equal(res.completedSession, null);
  assert.equal(res.state.status, 'idle');
  assert.equal(res.state.mode, MODES.shortBreak);
});

test('autoStartNext immediately starts next phase on natural completion', () => {
  const settings = { ...DEFAULT_SETTINGS, focusMinutes: 1, shortBreakMinutes: 5, autoStartNext: true };
  const t0 = 1_700_000_000_000;
  const running = startTimer(createPomodoroState(settings), t0);
  const tick = tickTimer(running, settings, t0 + 60_000);

  assert.ok(tick.completedSession);
  assert.equal(tick.completedSession.durationMinutes, 1);
  assert.equal(tick.state.mode, MODES.shortBreak);
  assert.equal(tick.state.status, 'running');
  assert.equal(tick.state.targetEndTime, t0 + 60_000 + 5 * 60_000);
});

test('hydrateTimerState restores running timer and resolves expired timer across page reloads', () => {
  const t0 = 1_700_000_000_000;
  const running = startTimer(createPomodoroState({ focusMinutes: 25 }), t0);

  // Still running after 5 minutes
  const mid = hydrateTimerState(running, DEFAULT_SETTINGS, t0 + 5 * 60_000);
  assert.equal(mid.completedSession, null);
  assert.equal(mid.state.status, 'running');
  assert.equal(mid.state.remainingMs, 20 * 60_000);

  // Expired after 30 minutes -> logs the completed focus session and waits in shortBreak
  const expired = hydrateTimerState(running, DEFAULT_SETTINGS, t0 + 30 * 60_000);
  assert.ok(expired.completedSession);
  assert.equal(expired.completedSession.durationMinutes, 25);
  assert.equal(expired.state.mode, MODES.shortBreak);
  assert.equal(expired.state.status, 'idle');
});

test('resetTimer, switchMode, applySettingsToTimer, formatTime, and getProgress', () => {
  const state = createPomodoroState({ focusMinutes: 25 });
  assert.equal(formatTime(25 * 60_000), '25:00');
  assert.equal(formatTime(200), '00:01');
  assert.equal(formatTime(0), '00:00');
  assert.equal(getProgress(state), 0);

  const halfDone = { ...state, remainingMs: state.durationMs / 2 };
  assert.equal(getProgress(halfDone), 0.5);

  const updatedIdle = applySettingsToTimer(state, { ...DEFAULT_SETTINGS, focusMinutes: 40 });
  assert.equal(updatedIdle.remainingMs, 40 * 60_000);

  const switched = switchMode(updatedIdle, MODES.longBreak, DEFAULT_SETTINGS);
  assert.equal(switched.mode, MODES.longBreak);
  assert.equal(switched.remainingMs, 15 * 60_000);

  const reset = resetTimer({ ...switched, remainingMs: 1000, status: 'paused' }, DEFAULT_SETTINGS);
  assert.equal(reset.status, 'idle');
  assert.equal(reset.remainingMs, 15 * 60_000);
});
