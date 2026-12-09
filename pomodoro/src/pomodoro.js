export const MODES = Object.freeze({
  focus: 'focus',
  shortBreak: 'shortBreak',
  longBreak: 'longBreak',
});

export const MODE_META = Object.freeze({
  focus: {
    id: 'focus',
    label: 'Foco',
    shortLabel: 'Foco',
    badge: 'Sesión de foco',
  },
  shortBreak: {
    id: 'shortBreak',
    label: 'Descanso corto',
    shortLabel: 'Corto',
    badge: 'Pausa breve',
  },
  longBreak: {
    id: 'longBreak',
    label: 'Descanso largo',
    shortLabel: 'Largo',
    badge: 'Recarga completa',
  },
});

export const DEFAULT_SETTINGS = Object.freeze({
  focusMinutes: 25,
  shortBreakMinutes: 5,
  longBreakMinutes: 15,
  cyclesBeforeLongBreak: 4,
  autoStartNext: false,
  soundEnabled: true,
  notificationsEnabled: false,
});

export function clampDuration(value, fallback) {
  const parsed = Number(value);
  if (!Number.isFinite(parsed)) return fallback;
  return Math.min(90, Math.max(1, Math.round(parsed)));
}

export function sanitizeSettings(raw = {}) {
  const input = raw && typeof raw === 'object' ? raw : {};
  const cycles = Number(input.cyclesBeforeLongBreak);
  return {
    focusMinutes: clampDuration(input.focusMinutes, DEFAULT_SETTINGS.focusMinutes),
    shortBreakMinutes: clampDuration(input.shortBreakMinutes, DEFAULT_SETTINGS.shortBreakMinutes),
    longBreakMinutes: clampDuration(input.longBreakMinutes, DEFAULT_SETTINGS.longBreakMinutes),
    cyclesBeforeLongBreak:
      Number.isFinite(cycles) && cycles >= 2 && cycles <= 8
        ? Math.round(cycles)
        : DEFAULT_SETTINGS.cyclesBeforeLongBreak,
    autoStartNext: Boolean(input.autoStartNext),
    soundEnabled: input.soundEnabled === undefined ? DEFAULT_SETTINGS.soundEnabled : Boolean(input.soundEnabled),
    notificationsEnabled: Boolean(input.notificationsEnabled),
  };
}

export function isValidMode(mode) {
  return mode === MODES.focus || mode === MODES.shortBreak || mode === MODES.longBreak;
}

export function getPhaseDurationMs(mode, settings = DEFAULT_SETTINGS) {
  const s = sanitizeSettings(settings);
  if (mode === MODES.shortBreak) return s.shortBreakMinutes * 60 * 1000;
  if (mode === MODES.longBreak) return s.longBreakMinutes * 60 * 1000;
  return s.focusMinutes * 60 * 1000;
}

export function createPomodoroState(settings = DEFAULT_SETTINGS, overrides = {}) {
  const s = sanitizeSettings(settings);
  const mode = isValidMode(overrides.mode) ? overrides.mode : MODES.focus;
  const durationMs = getPhaseDurationMs(mode, s);
  const completedFocusInCycle = Number.isInteger(overrides.completedFocusInCycle)
    ? Math.max(0, Math.min(s.cyclesBeforeLongBreak, overrides.completedFocusInCycle))
    : 0;

  return {
    mode,
    status: 'idle',
    durationMs,
    remainingMs: durationMs,
    targetEndTime: null,
    completedFocusInCycle,
    pinnedEventId: typeof overrides.pinnedEventId === 'string' ? overrides.pinnedEventId : null,
  };
}

export function startTimer(state, now = Date.now()) {
  if (state.status === 'running') return state;
  const remainingMs = state.remainingMs > 0 ? state.remainingMs : state.durationMs;
  return {
    ...state,
    status: 'running',
    remainingMs,
    targetEndTime: now + remainingMs,
  };
}

export function pauseTimer(state, now = Date.now()) {
  if (state.status !== 'running') return state;
  const remainingMs =
    typeof state.targetEndTime === 'number'
      ? Math.max(0, state.targetEndTime - now)
      : state.remainingMs;
  return {
    ...state,
    status: 'paused',
    remainingMs,
    targetEndTime: null,
  };
}

export function resetTimer(state, settings = DEFAULT_SETTINGS) {
  const durationMs = getPhaseDurationMs(state.mode, settings);
  return {
    ...state,
    status: 'idle',
    durationMs,
    remainingMs: durationMs,
    targetEndTime: null,
  };
}

export function switchMode(state, mode, settings = DEFAULT_SETTINGS) {
  const nextMode = isValidMode(mode) ? mode : MODES.focus;
  const durationMs = getPhaseDurationMs(nextMode, settings);
  return {
    ...state,
    mode: nextMode,
    status: 'idle',
    durationMs,
    remainingMs: durationMs,
    targetEndTime: null,
  };
}

export function getNextPhase(mode, completedFocusInCycle, cyclesBeforeLongBreak = 4) {
  if (mode === MODES.focus) {
    const nextCount = completedFocusInCycle + 1;
    if (nextCount >= cyclesBeforeLongBreak) {
      return {
        nextMode: MODES.longBreak,
        nextCompletedInCycle: cyclesBeforeLongBreak,
      };
    }
    return {
      nextMode: MODES.shortBreak,
      nextCompletedInCycle: nextCount,
    };
  }

  if (mode === MODES.longBreak) {
    return {
      nextMode: MODES.focus,
      nextCompletedInCycle: 0,
    };
  }

  return {
    nextMode: MODES.focus,
    nextCompletedInCycle: completedFocusInCycle,
  };
}

export function completePhase(state, settings = DEFAULT_SETTINGS, now = Date.now(), options = {}) {
  const { skipped = false } = options;
  const s = sanitizeSettings(settings);
  const { nextMode, nextCompletedInCycle } = getNextPhase(
    state.mode,
    state.completedFocusInCycle,
    s.cyclesBeforeLongBreak
  );

  const completedSession =
    !skipped && state.mode === MODES.focus
      ? {
          mode: MODES.focus,
          durationMinutes: Math.max(1, Math.round(state.durationMs / 60000)),
          completedAt: now,
          eventId: state.pinnedEventId || null,
        }
      : null;

  const nextDurationMs = getPhaseDurationMs(nextMode, s);
  const shouldAutoStart = !skipped && s.autoStartNext;

  const nextState = {
    ...state,
    mode: nextMode,
    status: shouldAutoStart ? 'running' : 'idle',
    durationMs: nextDurationMs,
    remainingMs: nextDurationMs,
    targetEndTime: shouldAutoStart ? now + nextDurationMs : null,
    completedFocusInCycle: nextCompletedInCycle,
  };

  return {
    state: nextState,
    completedSession,
    previousMode: state.mode,
    skipped,
  };
}

export function tickTimer(state, settings = DEFAULT_SETTINGS, now = Date.now()) {
  if (state.status !== 'running' || typeof state.targetEndTime !== 'number') {
    return { state, completedSession: null, previousMode: null, skipped: false };
  }

  const remainingMs = Math.max(0, state.targetEndTime - now);
  if (remainingMs <= 0) {
    return completePhase(state, settings, now, { skipped: false });
  }

  return {
    state: {
      ...state,
      remainingMs,
    },
    completedSession: null,
    previousMode: null,
    skipped: false,
  };
}

export function applySettingsToTimer(state, settings) {
  const s = sanitizeSettings(settings);
  const nextCompleted = Math.min(state.completedFocusInCycle, s.cyclesBeforeLongBreak);
  if (state.status !== 'idle') {
    return {
      ...state,
      completedFocusInCycle: nextCompleted,
    };
  }
  const durationMs = getPhaseDurationMs(state.mode, s);
  return {
    ...state,
    durationMs,
    remainingMs: durationMs,
    completedFocusInCycle: nextCompleted,
  };
}

export function hydrateTimerState(savedTimer, settings = DEFAULT_SETTINGS, now = Date.now()) {
  const s = sanitizeSettings(settings);
  if (!savedTimer || typeof savedTimer !== 'object') {
    return {
      state: createPomodoroState(s),
      completedSession: null,
    };
  }

  const mode = isValidMode(savedTimer.mode) ? savedTimer.mode : MODES.focus;
  const fallbackDuration = getPhaseDurationMs(mode, s);
  const durationMs =
    typeof savedTimer.durationMs === 'number' && savedTimer.durationMs > 0
      ? savedTimer.durationMs
      : fallbackDuration;
  const completedFocusInCycle = Number.isInteger(savedTimer.completedFocusInCycle)
    ? Math.max(0, Math.min(s.cyclesBeforeLongBreak, savedTimer.completedFocusInCycle))
    : 0;
  const pinnedEventId = typeof savedTimer.pinnedEventId === 'string' ? savedTimer.pinnedEventId : null;

  if (savedTimer.status === 'running' && typeof savedTimer.targetEndTime === 'number') {
    const remainingMs = savedTimer.targetEndTime - now;
    if (remainingMs > 0) {
      return {
        state: {
          mode,
          status: 'running',
          durationMs,
          remainingMs: Math.min(durationMs, remainingMs),
          targetEndTime: savedTimer.targetEndTime,
          completedFocusInCycle,
          pinnedEventId,
        },
        completedSession: null,
      };
    }

    // Timer expired while page was closed: resolve completion at its original targetEndTime
    const expiredState = {
      mode,
      status: 'running',
      durationMs,
      remainingMs: 0,
      targetEndTime: savedTimer.targetEndTime,
      completedFocusInCycle,
      pinnedEventId,
    };
    const resolved = completePhase(expiredState, { ...s, autoStartNext: false }, savedTimer.targetEndTime, {
      skipped: false,
    });
    return {
      state: resolved.state,
      completedSession: resolved.completedSession,
    };
  }

  if (savedTimer.status === 'paused' && typeof savedTimer.remainingMs === 'number') {
    const remainingMs = Math.max(1000, Math.min(durationMs, savedTimer.remainingMs));
    return {
      state: {
        mode,
        status: 'paused',
        durationMs,
        remainingMs,
        targetEndTime: null,
        completedFocusInCycle,
        pinnedEventId,
      },
      completedSession: null,
    };
  }

  return {
    state: createPomodoroState(s, { mode, completedFocusInCycle, pinnedEventId }),
    completedSession: null,
  };
}

export function formatTime(ms) {
  const totalSeconds = Math.max(0, Math.ceil(ms / 1000));
  const minutes = Math.floor(totalSeconds / 60);
  const seconds = totalSeconds % 60;
  return `${String(minutes).padStart(2, '0')}:${String(seconds).padStart(2, '0')}`;
}

export function getProgress(state) {
  if (!state || !state.durationMs || state.durationMs <= 0) return 0;
  const ratio = 1 - state.remainingMs / state.durationMs;
  return Math.max(0, Math.min(1, ratio));
}
