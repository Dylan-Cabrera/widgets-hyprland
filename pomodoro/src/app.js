import {
  WEEKDAY_LABELS,
  getTodayKey,
  getMonthGrid,
  shiftMonth,
  formatMonthYear,
  formatFullDate,
  sortEventsForDay,
  isValidTimeString,
} from './calendar.js';
import {
  MODES,
  MODE_META,
  sanitizeSettings,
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
} from './pomodoro.js';
import { loadState, saveState } from './storage.js';
import { playCompletionChime } from './audio.js';

const RING_RADIUS = 114;
const RING_CIRCUMFERENCE = 2 * Math.PI * RING_RADIUS;

const persisted = loadState();
const nowDate = new Date();
const todayKey = getTodayKey(nowDate);

const hydrated = hydrateTimerState(persisted.timer, persisted.settings, Date.now());

const appState = {
  theme: persisted.theme,
  events: persisted.events,
  pomodoroLogs: persisted.pomodoroLogs,
  settings: persisted.settings,
  timer: hydrated.state,
  viewYear: nowDate.getFullYear(),
  viewMonth: nowDate.getMonth(),
  selectedDateKey: todayKey,
  selectedColor: 'coral',
  settingsOpen: false,
};

// If a running focus session finished while the tab was closed, record it immediately
if (hydrated.completedSession) {
  recordCompletedSession(hydrated.completedSession);
}

// Clear pinnedEventId if that event no longer exists
if (appState.timer.pinnedEventId && !findEventById(appState.timer.pinnedEventId)) {
  appState.timer = { ...appState.timer, pinnedEventId: null };
}

const el = {
  html: document.documentElement,
  todaySubtitle: document.getElementById('today-subtitle'),
  headerPomoCount: document.getElementById('header-pomo-count'),
  themeToggle: document.getElementById('theme-toggle'),
  themeIcon: document.getElementById('theme-icon'),
  themeLabel: document.getElementById('theme-label'),

  monthTitle: document.getElementById('month-title'),
  monthSummary: document.getElementById('month-summary'),
  prevMonthBtn: document.getElementById('prev-month-btn'),
  todayBtn: document.getElementById('today-btn'),
  nextMonthBtn: document.getElementById('next-month-btn'),
  weekdayRow: document.getElementById('weekday-row'),
  calendarGrid: document.getElementById('calendar-grid'),

  selectedDateTitle: document.getElementById('selected-date-title'),
  selectedDateMeta: document.getElementById('selected-date-meta'),
  eventForm: document.getElementById('event-form'),
  eventTitleInput: document.getElementById('event-title-input'),
  eventTimeInput: document.getElementById('event-time-input'),
  eventColorPicker: document.getElementById('event-color-picker'),
  eventList: document.getElementById('event-list'),
  dayLogsWrapper: document.getElementById('day-logs-wrapper'),
  dayLogsTotal: document.getElementById('day-logs-total'),
  dayLogsList: document.getElementById('day-logs-list'),

  phaseBadge: document.getElementById('phase-badge'),
  settingsToggleBtn: document.getElementById('settings-toggle-btn'),
  settingsDrawer: document.getElementById('settings-drawer'),
  modeTabs: Array.from(document.querySelectorAll('.mode-tab')),
  pinnedTaskTitle: document.getElementById('pinned-task-title'),
  unpinTaskBtn: document.getElementById('unpin-task-btn'),
  ringProgress: document.getElementById('ring-progress'),
  timerDisplay: document.getElementById('timer-display'),
  timerStatusText: document.getElementById('timer-status-text'),
  cycleDots: document.getElementById('cycle-dots'),
  startPauseBtn: document.getElementById('start-pause-btn'),
  resetBtn: document.getElementById('reset-btn'),
  skipBtn: document.getElementById('skip-btn'),

  settingFocus: document.getElementById('setting-focus'),
  settingShort: document.getElementById('setting-short'),
  settingLong: document.getElementById('setting-long'),
  settingAutostart: document.getElementById('setting-autostart'),
  settingSound: document.getElementById('setting-sound'),
  settingNotifications: document.getElementById('setting-notifications'),
  testSoundBtn: document.getElementById('test-sound-btn'),

  statPomodorosToday: document.getElementById('stat-pomodoros-today'),
  statMinutesToday: document.getElementById('stat-minutes-today'),
  toastRegion: document.getElementById('toast-region'),
};

el.ringProgress.style.strokeDasharray = `${RING_CIRCUMFERENCE} ${RING_CIRCUMFERENCE}`;

function createId(prefix) {
  if (typeof crypto !== 'undefined' && typeof crypto.randomUUID === 'function') {
    return `${prefix}_${crypto.randomUUID()}`;
  }
  return `${prefix}_${Date.now()}_${Math.random().toString(36).slice(2, 8)}`;
}

function findEventById(id) {
  return appState.events.find((ev) => ev.id === id) || null;
}

function persist() {
  saveState({
    theme: appState.theme,
    events: appState.events,
    pomodoroLogs: appState.pomodoroLogs,
    settings: appState.settings,
    timer: appState.timer,
  });
}

function showToast(message) {
  const toast = document.createElement('div');
  toast.className = 'toast';
  toast.textContent = message;
  el.toastRegion.appendChild(toast);
  setTimeout(() => {
    toast.remove();
  }, 3400);
}

function sendBrowserNotification(title, body) {
  if (!appState.settings.notificationsEnabled) return;
  if (typeof Notification === 'undefined' || Notification.permission !== 'granted') return;
  try {
    new Notification(title, { body });
  } catch {
    // Ignore notification errors in restricted contexts
  }
}

function recordCompletedSession(session) {
  const dateKey = getTodayKey(new Date(session.completedAt));
  const pinnedEvent = session.eventId ? findEventById(session.eventId) : null;

  appState.pomodoroLogs.push({
    id: createId('log'),
    dateKey,
    durationMinutes: session.durationMinutes,
    completedAt: session.completedAt,
    eventId: pinnedEvent ? pinnedEvent.id : null,
    eventTitle: pinnedEvent ? pinnedEvent.title : '',
  });

  if (pinnedEvent) {
    pinnedEvent.pomodorosCompleted = (pinnedEvent.pomodorosCompleted || 0) + 1;
  }
}

function handlePhaseTransition(result) {
  appState.timer = result.state;

  if (result.completedSession) {
    recordCompletedSession(result.completedSession);
  }

  if (!result.skipped) {
    if (appState.settings.soundEnabled) {
      playCompletionChime(result.previousMode);
    }

    if (result.previousMode === MODES.focus) {
      const mins = result.completedSession ? result.completedSession.durationMinutes : appState.settings.focusMinutes;
      const msg = `¡Pomodoro completado! +${mins} min registrados en hoy.`;
      showToast(msg);
      sendBrowserNotification('¡Pomodoro completado!', msg);
    } else {
      const msg = 'Descanso terminado. ¡Listo para otra sesión de foco!';
      showToast(msg);
      sendBrowserNotification('Descanso finalizado', msg);
    }
  }

  persist();
  renderAll();
}

function renderWeekdays() {
  el.weekdayRow.innerHTML = '';
  WEEKDAY_LABELS.forEach((label) => {
    const span = document.createElement('span');
    span.className = 'weekday-label';
    span.textContent = label;
    el.weekdayRow.appendChild(span);
  });
}

function renderTheme() {
  el.html.dataset.theme = appState.theme;
  const isDark = appState.theme === 'dark';
  el.themeIcon.textContent = isDark ? '☀' : '☾';
  el.themeLabel.textContent = isDark ? 'Claro' : 'Oscuro';
}

function renderCalendar() {
  const liveTodayKey = getTodayKey();
  el.todaySubtitle.textContent = `Hoy es ${formatFullDate(liveTodayKey)}`;
  el.monthTitle.textContent = formatMonthYear(appState.viewYear, appState.viewMonth);

  const cells = getMonthGrid(appState.viewYear, appState.viewMonth);
  const eventsByDate = new Map();
  const logsByDate = new Map();

  for (const ev of appState.events) {
    if (!eventsByDate.has(ev.dateKey)) eventsByDate.set(ev.dateKey, []);
    eventsByDate.get(ev.dateKey).push(ev);
  }

  for (const log of appState.pomodoroLogs) {
    logsByDate.set(log.dateKey, (logsByDate.get(log.dateKey) || 0) + 1);
  }

  // Monthly summary count
  const monthPrefix = `${appState.viewYear}-${String(appState.viewMonth + 1).padStart(2, '0')}-`;
  const monthEventCount = appState.events.filter((ev) => ev.dateKey.startsWith(monthPrefix)).length;
  const monthPomoCount = appState.pomodoroLogs.filter((l) => l.dateKey.startsWith(monthPrefix)).length;
  el.monthSummary.textContent = `${monthEventCount} tareas · ${monthPomoCount} pomodoros`;

  el.calendarGrid.innerHTML = '';
  for (const cell of cells) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'day-cell';
    btn.dataset.dateKey = cell.dateKey;
    if (!cell.isCurrentMonth) btn.classList.add('is-outside');
    if (cell.dateKey === liveTodayKey) btn.classList.add('is-today');
    if (cell.dateKey === appState.selectedDateKey) btn.classList.add('is-selected');
    btn.setAttribute('aria-pressed', String(cell.dateKey === appState.selectedDateKey));
    btn.setAttribute('aria-label', formatFullDate(cell.dateKey));

    const top = document.createElement('div');
    top.className = 'day-cell-top';

    const num = document.createElement('span');
    num.className = 'day-number';
    num.textContent = String(cell.day);
    top.appendChild(num);

    const pomoCount = logsByDate.get(cell.dateKey) || 0;
    if (pomoCount > 0) {
      const badge = document.createElement('span');
      badge.className = 'day-pomo-badge';
      badge.textContent = `${pomoCount}🍅`;
      badge.title = `${pomoCount} pomodoro${pomoCount === 1 ? '' : 's'} completado${pomoCount === 1 ? '' : 's'}`;
      top.appendChild(badge);
    }

    btn.appendChild(top);

    const dayEvents = eventsByDate.get(cell.dateKey) || [];
    if (dayEvents.length > 0) {
      const dots = document.createElement('div');
      dots.className = 'day-dots';
      const maxDots = 4;
      dayEvents.slice(0, maxDots).forEach((ev) => {
        const dot = document.createElement('span');
        dot.className = 'event-dot';
        dot.dataset.color = ev.color;
        if (ev.done) dot.classList.add('is-done');
        dots.appendChild(dot);
      });
      if (dayEvents.length > maxDots) {
        const more = document.createElement('span');
        more.className = 'day-more';
        more.textContent = `+${dayEvents.length - maxDots}`;
        dots.appendChild(more);
      }
      btn.appendChild(dots);
    }

    el.calendarGrid.appendChild(btn);
  }
}

function renderAgenda() {
  const dateKey = appState.selectedDateKey;
  const liveTodayKey = getTodayKey();
  const formatted = formatFullDate(dateKey);
  el.selectedDateTitle.textContent = dateKey === liveTodayKey ? `Hoy · ${formatted}` : formatted;

  const dayEvents = sortEventsForDay(appState.events.filter((ev) => ev.dateKey === dateKey));
  const doneCount = dayEvents.filter((ev) => ev.done).length;
  el.selectedDateMeta.textContent =
    dayEvents.length === 0
      ? 'Sin tareas agendadas para este día'
      : `${dayEvents.length} ${dayEvents.length === 1 ? 'tarea' : 'tareas'} (${doneCount} completadas)`;

  el.eventList.innerHTML = '';
  if (dayEvents.length === 0) {
    const empty = document.createElement('li');
    empty.className = 'event-empty';
    empty.textContent = 'Agregá una tarea arriba y tocá "Enfocar" para trabajarla con el Pomodoro.';
    el.eventList.appendChild(empty);
  } else {
    for (const ev of dayEvents) {
      const li = document.createElement('li');
      li.className = 'event-item';
      const isPinned = appState.timer.pinnedEventId === ev.id;
      if (isPinned) li.classList.add('is-pinned');
      if (ev.done) li.classList.add('is-done');

      const left = document.createElement('div');
      left.className = 'event-left';

      const checkbox = document.createElement('input');
      checkbox.type = 'checkbox';
      checkbox.className = 'event-check';
      checkbox.checked = ev.done;
      checkbox.setAttribute('aria-label', `Marcar "${ev.title}" como completada`);
      checkbox.addEventListener('change', () => {
        ev.done = checkbox.checked;
        persist();
        renderCalendar();
        renderAgenda();
      });

      const bar = document.createElement('span');
      bar.className = 'event-color-bar';
      bar.dataset.color = ev.color;

      const info = document.createElement('div');
      info.className = 'event-info';

      if (ev.time) {
        const timeChip = document.createElement('span');
        timeChip.className = 'event-time';
        timeChip.textContent = ev.time;
        info.appendChild(timeChip);
      }

      const title = document.createElement('span');
      title.className = 'event-title';
      title.textContent = ev.title;
      info.appendChild(title);

      if (ev.pomodorosCompleted > 0) {
        const pomoPill = document.createElement('span');
        pomoPill.className = 'event-pomo-count';
        pomoPill.textContent = `${ev.pomodorosCompleted}🍅`;
        info.appendChild(pomoPill);
      }

      left.append(checkbox, bar, info);

      const actions = document.createElement('div');
      actions.className = 'event-actions';

      const pinBtn = document.createElement('button');
      pinBtn.type = 'button';
      pinBtn.className = 'focus-pin-btn';
      pinBtn.textContent = isPinned ? 'Enfocando' : 'Enfocar';
      pinBtn.addEventListener('click', () => {
        const nextPin = isPinned ? null : ev.id;
        appState.timer = { ...appState.timer, pinnedEventId: nextPin };
        persist();
        renderAgenda();
        renderPomodoro();
        if (nextPin) showToast(`Enfocando en: ${ev.title}`);
      });

      const delBtn = document.createElement('button');
      delBtn.type = 'button';
      delBtn.className = 'delete-btn';
      delBtn.textContent = '×';
      delBtn.setAttribute('aria-label', `Eliminar "${ev.title}"`);
      delBtn.title = 'Eliminar';
      delBtn.addEventListener('click', () => {
        appState.events = appState.events.filter((item) => item.id !== ev.id);
        if (appState.timer.pinnedEventId === ev.id) {
          appState.timer = { ...appState.timer, pinnedEventId: null };
        }
        persist();
        renderAll();
      });

      actions.append(pinBtn, delBtn);
      li.append(left, actions);
      el.eventList.appendChild(li);
    }
  }

  // Render completed Pomodoro logs for the selected date
  const dayLogs = appState.pomodoroLogs.filter((l) => l.dateKey === dateKey);
  if (dayLogs.length === 0) {
    el.dayLogsWrapper.hidden = true;
  } else {
    el.dayLogsWrapper.hidden = false;
    const totalMins = dayLogs.reduce((sum, l) => sum + l.durationMinutes, 0);
    el.dayLogsTotal.textContent = `${dayLogs.length} sesiones · ${totalMins} min`;
    el.dayLogsList.innerHTML = '';
    dayLogs.forEach((log) => {
      const li = document.createElement('li');
      li.className = 'day-log-chip';
      const timeStr = new Date(log.completedAt).toLocaleTimeString('es-AR', {
        hour: '2-digit',
        minute: '2-digit',
        hour12: false,
      });
      li.textContent = log.eventTitle
        ? `${timeStr} · ${log.durationMinutes}m · ${log.eventTitle}`
        : `${timeStr} · ${log.durationMinutes}m foco`;
      el.dayLogsList.appendChild(li);
    });
  }
}

function renderPomodoro() {
  const { timer, settings } = appState;
  const meta = MODE_META[timer.mode] || MODE_META.focus;

  el.html.dataset.phase = timer.mode;
  el.phaseBadge.textContent = meta.badge;

  el.modeTabs.forEach((tab) => {
    const active = tab.dataset.mode === timer.mode;
    tab.classList.toggle('is-active', active);
    tab.setAttribute('aria-selected', String(active));
  });

  const pinned = timer.pinnedEventId ? findEventById(timer.pinnedEventId) : null;
  if (pinned) {
    el.pinnedTaskTitle.textContent = pinned.title;
    el.pinnedTaskTitle.classList.remove('is-empty');
    el.unpinTaskBtn.hidden = false;
  } else {
    el.pinnedTaskTitle.textContent = 'Elegí una tarea del calendario o iniciá libre';
    el.pinnedTaskTitle.classList.add('is-empty');
    el.unpinTaskBtn.hidden = true;
  }

  const formattedTime = formatTime(timer.remainingMs);
  el.timerDisplay.textContent = formattedTime;

  const progress = getProgress(timer);
  const dashOffset = RING_CIRCUMFERENCE * (1 - progress);
  el.ringProgress.style.strokeDashoffset = String(dashOffset);

  if (timer.status === 'running') {
    el.timerStatusText.textContent = 'En curso...';
    el.startPauseBtn.textContent = 'Pausar';
    document.title = `${formattedTime} · ${meta.shortLabel} | Calendario & Pomodoro`;
  } else if (timer.status === 'paused') {
    el.timerStatusText.textContent = 'En pausa';
    el.startPauseBtn.textContent = 'Reanudar';
    document.title = `⏸ ${formattedTime} · ${meta.shortLabel} | Calendario & Pomodoro`;
  } else {
    el.timerStatusText.textContent = 'Listo para empezar';
    el.startPauseBtn.textContent = 'Iniciar';
    document.title = 'Calendario & Pomodoro Studio';
  }

  // Cycle progress dots
  el.cycleDots.innerHTML = '';
  for (let i = 0; i < settings.cyclesBeforeLongBreak; i += 1) {
    const dot = document.createElement('span');
    dot.className = 'cycle-dot';
    if (i < timer.completedFocusInCycle) dot.classList.add('is-filled');
    el.cycleDots.appendChild(dot);
  }
}

function renderStats() {
  const liveTodayKey = getTodayKey();
  const todayLogs = appState.pomodoroLogs.filter((l) => l.dateKey === liveTodayKey);
  const count = todayLogs.length;
  const minutes = todayLogs.reduce((sum, l) => sum + l.durationMinutes, 0);

  el.statPomodorosToday.textContent = String(count);
  el.statMinutesToday.textContent = `${minutes} min`;
  el.headerPomoCount.textContent = `${count} ${count === 1 ? 'pomodoro' : 'pomodoros'} hoy`;
}

function renderSettingsInputs() {
  el.settingFocus.value = String(appState.settings.focusMinutes);
  el.settingShort.value = String(appState.settings.shortBreakMinutes);
  el.settingLong.value = String(appState.settings.longBreakMinutes);
  el.settingAutostart.checked = appState.settings.autoStartNext;
  el.settingSound.checked = appState.settings.soundEnabled;
  el.settingNotifications.checked = appState.settings.notificationsEnabled;
}

function renderAll() {
  renderTheme();
  renderCalendar();
  renderAgenda();
  renderPomodoro();
  renderStats();
  renderSettingsInputs();
}

// --- EVENT LISTENERS ---

el.themeToggle.addEventListener('click', () => {
  appState.theme = appState.theme === 'dark' ? 'light' : 'dark';
  persist();
  renderTheme();
});

el.prevMonthBtn.addEventListener('click', () => {
  const next = shiftMonth(appState.viewYear, appState.viewMonth, -1);
  appState.viewYear = next.year;
  appState.viewMonth = next.month;
  renderCalendar();
});

el.nextMonthBtn.addEventListener('click', () => {
  const next = shiftMonth(appState.viewYear, appState.viewMonth, 1);
  appState.viewYear = next.year;
  appState.viewMonth = next.month;
  renderCalendar();
});

el.todayBtn.addEventListener('click', () => {
  const now = new Date();
  appState.viewYear = now.getFullYear();
  appState.viewMonth = now.getMonth();
  appState.selectedDateKey = getTodayKey(now);
  renderCalendar();
  renderAgenda();
});

el.calendarGrid.addEventListener('click', (event) => {
  const cell = event.target.closest('.day-cell');
  if (!cell || !cell.dataset.dateKey) return;
  appState.selectedDateKey = cell.dataset.dateKey;
  const [y, m] = cell.dataset.dateKey.split('-').map(Number);
  appState.viewYear = y;
  appState.viewMonth = m - 1;
  renderCalendar();
  renderAgenda();
});

el.eventColorPicker.addEventListener('click', (event) => {
  const btn = event.target.closest('.color-dot');
  if (!btn || !btn.dataset.color) return;
  appState.selectedColor = btn.dataset.color;
  el.eventColorPicker.querySelectorAll('.color-dot').forEach((dot) => {
    const selected = dot === btn;
    dot.classList.toggle('is-selected', selected);
    dot.setAttribute('aria-checked', String(selected));
  });
});

el.eventForm.addEventListener('submit', (event) => {
  event.preventDefault();
  const title = el.eventTitleInput.value.trim();
  const time = el.eventTimeInput.value.trim();
  if (!title) return;
  if (time && !isValidTimeString(time)) return;

  appState.events.push({
    id: createId('ev'),
    dateKey: appState.selectedDateKey,
    title: title.slice(0, 120),
    time,
    color: appState.selectedColor,
    done: false,
    pomodorosCompleted: 0,
    createdAt: Date.now(),
  });

  el.eventTitleInput.value = '';
  el.eventTimeInput.value = '';
  persist();
  renderCalendar();
  renderAgenda();
});

el.modeTabs.forEach((tab) => {
  tab.addEventListener('click', () => {
    const mode = tab.dataset.mode;
    appState.timer = switchMode(appState.timer, mode, appState.settings);
    persist();
    renderPomodoro();
  });
});

el.unpinTaskBtn.addEventListener('click', () => {
  appState.timer = { ...appState.timer, pinnedEventId: null };
  persist();
  renderAgenda();
  renderPomodoro();
});

function toggleStartPause() {
  if (appState.timer.status === 'running') {
    appState.timer = pauseTimer(appState.timer, Date.now());
  } else {
    appState.timer = startTimer(appState.timer, Date.now());
  }
  persist();
  renderPomodoro();
}

el.startPauseBtn.addEventListener('click', toggleStartPause);

el.resetBtn.addEventListener('click', () => {
  appState.timer = resetTimer(appState.timer, appState.settings);
  persist();
  renderPomodoro();
});

el.skipBtn.addEventListener('click', () => {
  const result = completePhase(appState.timer, appState.settings, Date.now(), { skipped: true });
  handlePhaseTransition(result);
});

el.settingsToggleBtn.addEventListener('click', () => {
  appState.settingsOpen = !appState.settingsOpen;
  el.settingsDrawer.hidden = !appState.settingsOpen;
  el.settingsToggleBtn.setAttribute('aria-expanded', String(appState.settingsOpen));
});

function handleSettingsChange() {
  appState.settings = sanitizeSettings({
    ...appState.settings,
    focusMinutes: el.settingFocus.value,
    shortBreakMinutes: el.settingShort.value,
    longBreakMinutes: el.settingLong.value,
    autoStartNext: el.settingAutostart.checked,
    soundEnabled: el.settingSound.checked,
    notificationsEnabled: el.settingNotifications.checked,
  });
  appState.timer = applySettingsToTimer(appState.timer, appState.settings);
  persist();
  renderPomodoro();
  renderSettingsInputs();
}

[el.settingFocus, el.settingShort, el.settingLong].forEach((input) => {
  input.addEventListener('change', handleSettingsChange);
});
el.settingAutostart.addEventListener('change', handleSettingsChange);
el.settingSound.addEventListener('change', handleSettingsChange);

el.settingNotifications.addEventListener('change', async () => {
  if (el.settingNotifications.checked && typeof Notification !== 'undefined') {
    if (Notification.permission === 'default') {
      const perm = await Notification.requestPermission();
      if (perm !== 'granted') {
        el.settingNotifications.checked = false;
        showToast('Permiso de notificaciones no concedido.');
      }
    } else if (Notification.permission === 'denied') {
      el.settingNotifications.checked = false;
      showToast('Las notificaciones están bloqueadas en el navegador.');
    }
  }
  handleSettingsChange();
});

el.testSoundBtn.addEventListener('click', () => {
  playCompletionChime(appState.timer.mode);
});

// Keyboard shortcuts (ignored while typing inside form controls)
document.addEventListener('keydown', (event) => {
  const tag = event.target && event.target.tagName;
  if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || event.metaKey || event.ctrlKey || event.altKey) {
    return;
  }

  if (event.code === 'Space') {
    event.preventDefault();
    toggleStartPause();
  } else if (event.key === 'r' || event.key === 'R') {
    event.preventDefault();
    appState.timer = resetTimer(appState.timer, appState.settings);
    persist();
    renderPomodoro();
  } else if (event.key === 's' || event.key === 'S') {
    event.preventDefault();
    const result = completePhase(appState.timer, appState.settings, Date.now(), { skipped: true });
    handlePhaseTransition(result);
  } else if (event.key === '1') {
    appState.timer = switchMode(appState.timer, MODES.focus, appState.settings);
    persist();
    renderPomodoro();
  } else if (event.key === '2') {
    appState.timer = switchMode(appState.timer, MODES.shortBreak, appState.settings);
    persist();
    renderPomodoro();
  } else if (event.key === '3') {
    appState.timer = switchMode(appState.timer, MODES.longBreak, appState.settings);
    persist();
    renderPomodoro();
  }
});

// Wall-clock tick loop (resilient to background tab throttling)
setInterval(() => {
  if (appState.timer.status !== 'running') return;
  const result = tickTimer(appState.timer, appState.settings, Date.now());
  if (result.previousMode) {
    handlePhaseTransition(result);
  } else {
    appState.timer = result.state;
    renderPomodoro();
  }
}, 250);

// Initial render
renderWeekdays();
renderAll();
persist();
