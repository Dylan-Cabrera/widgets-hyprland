(function (root, factory) {
  if (typeof module === 'object' && module.exports) {
    module.exports = factory();
  } else {
    root.RinconState = factory();
  }
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';

  const STORAGE_KEY = 'rincon_state_v1';

  const CHANNEL_KEYS = ['rain', 'drops', 'vinyl', 'chords', 'thunder'];

  const DEFAULT_MIX = Object.freeze({
    rain: 0.55,
    drops: 0.3,
    vinyl: 0.25,
    chords: 0.35,
    thunder: 0.15
  });

  const SKY_MOODS = Object.freeze([
    { id: 'auto', label: 'Auto' },
    { id: 'lluvia', label: 'Lluvia' },
    { id: 'atardecer', label: 'Atardecer' },
    { id: 'madrugada', label: 'Madrugada' }
  ]);

  const VALID_SKY_MOODS = new Set(SKY_MOODS.map((m) => m.id));

  const PRESETS = Object.freeze([
    {
      id: 'lluvia',
      key: '1',
      label: 'Lluvia de madrugada',
      hint: 'Lluvia pareja, gotas en el vidrio y un trueno lejano.',
      skyMood: 'lluvia',
      mix: { rain: 0.68, drops: 0.42, vinyl: 0.2, chords: 0.28, thunder: 0.25 }
    },
    {
      id: 'mate',
      key: '2',
      label: 'Mate y código',
      hint: 'Vinilo tibio, acordes suaves y lluvia bajita de fondo.',
      skyMood: 'auto',
      mix: { rain: 0.22, drops: 0.15, vinyl: 0.42, chords: 0.48, thunder: 0.0 }
    },
    {
      id: 'noche',
      key: '3',
      label: 'Noche tranquila',
      hint: 'Acordes lentos y cielo estrellado sin apuro.',
      skyMood: 'madrugada',
      mix: { rain: 0.12, drops: 0.08, vinyl: 0.18, chords: 0.52, thunder: 0.05 }
    },
    {
      id: 'silencio',
      key: '4',
      label: 'Silencio',
      hint: 'Solo la ventana y la compañía visual.',
      skyMood: 'auto',
      mix: { rain: 0, drops: 0, vinyl: 0, chords: 0, thunder: 0 }
    }
  ]);

  const PLANT_STAGES = Object.freeze([
    {
      index: 0,
      minMinutes: 0,
      name: 'Semilla',
      description: 'Recién plantada. Quedate un rato y asoma.'
    },
    {
      index: 1,
      minMinutes: 5,
      name: 'Brote',
      description: 'Ya asomó el primer brote verde.'
    },
    {
      index: 2,
      minMinutes: 20,
      name: 'Hoja nueva',
      description: 'Hojas firmes buscando la luz de la ventana.'
    },
    {
      index: 3,
      minMinutes: 45,
      name: 'Pimpollo',
      description: 'Se viene un pimpollo tibio en la maceta.'
    },
    {
      index: 4,
      minMinutes: 90,
      name: 'En flor',
      description: 'Floreció tu rincón de foco.'
    }
  ]);

  const BREAK_CARDS = Object.freeze([
    'Mirá algo a más de 6 metros durante 20 segundos. Los ojos te lo van a agradecer.',
    'Soltá los hombros hacia abajo y aflojá la mandíbula. Seguro estabas apretando sin darte cuenta.',
    'Tomate un vaso de agua fresca antes de volver a la pantalla.',
    'Si el mate ya está lavado, este es tu momento oficial para cambiar la yerba.',
    'Parate y caminá 20 pasos por la casa aunque no tengas adónde ir.',
    'Estirá los brazos arriba de la cabeza y girá suave las muñecas 5 veces para cada lado.',
    'Asomate a una ventana real y mirá el cielo medio minuto.',
    'Hacé tres exhalaciones largas por la boca, más lentas que la inhalación.',
    'Incliná suave la oreja derecha hacia el hombro derecho 10 segundos, y después cambiá de lado.',
    'Cerrá los ojos 15 segundos y prestá atención solo a los sonidos de alrededor.',
    'Frotá las palmas hasta entibiarlas y apoyalas suaves sobre los ojos cerrados.',
    'No mires el celu en este recreo: dale un respiro de verdad a la cabeza.'
  ]);

  const MATE_NOTES = Object.freeze([
    'Un buen amargo acomoda cualquier bug.',
    'Ojo que no hierva el agua.',
    'Pausa chica, cabeza fresca.',
    'Cebada tranquila, código limpio.',
    'Un matecito y seguimos.',
    'No te olvides de tomar agua también.',
    'Buen ritmo, che. Paso a paso.',
    'Sin apuro, que sale mejor.'
  ]);

  const BREATHING_PHASES = Object.freeze([
    { id: 'inhale', label: 'Inhalá', seconds: 4 },
    { id: 'hold', label: 'Sostené', seconds: 7 },
    { id: 'exhale', label: 'Exhalá', seconds: 8 }
  ]);

  const BREATHING_CYCLE_SECONDS = BREATHING_PHASES.reduce((acc, p) => acc + p.seconds, 0);

  function clamp(value, min, max) {
    const num = Number(value);
    if (!Number.isFinite(num)) return min;
    if (num < min) return min;
    if (num > max) return max;
    return num;
  }

  function createDefaultState() {
    return {
      mode: 'foco',
      skyMood: 'auto',
      presetId: 'mate',
      masterVolume: 0.35,
      lampOn: true,
      mixerOpen: false,
      focusMinutes: 0,
      lastCardIndex: -1,
      mix: Object.assign({}, PRESETS[1].mix)
    };
  }

  function sanitizeMix(rawMix, fallbackMix) {
    const base = fallbackMix || DEFAULT_MIX;
    const out = {};
    for (let i = 0; i < CHANNEL_KEYS.length; i++) {
      const k = CHANNEL_KEYS[i];
      const val = rawMix && rawMix[k] !== undefined ? rawMix[k] : base[k];
      out[k] = clamp(val, 0, 1);
    }
    return out;
  }

  function sanitizeState(raw) {
    const defaults = createDefaultState();
    if (!raw || typeof raw !== 'object') {
      return defaults;
    }

    const mode = raw.mode === 'recreo' ? 'recreo' : 'foco';
    const skyMood = VALID_SKY_MOODS.has(raw.skyMood) ? raw.skyMood : defaults.skyMood;
    const presetMatch = PRESETS.find((p) => p.id === raw.presetId);
    const presetId = presetMatch ? presetMatch.id : (raw.presetId === 'custom' ? 'custom' : defaults.presetId);

    const masterVolume = raw.masterVolume !== undefined
      ? clamp(raw.masterVolume, 0, 1)
      : defaults.masterVolume;

    const focusMinutes = raw.focusMinutes !== undefined
      ? clamp(raw.focusMinutes, 0, 100000)
      : defaults.focusMinutes;

    const lastCardIndex = Number.isInteger(raw.lastCardIndex) &&
      raw.lastCardIndex >= -1 &&
      raw.lastCardIndex < BREAK_CARDS.length
      ? raw.lastCardIndex
      : -1;

    return {
      mode,
      skyMood,
      presetId,
      masterVolume,
      lampOn: typeof raw.lampOn === 'boolean' ? raw.lampOn : defaults.lampOn,
      mixerOpen: typeof raw.mixerOpen === 'boolean' ? raw.mixerOpen : defaults.mixerOpen,
      focusMinutes,
      lastCardIndex,
      mix: sanitizeMix(raw.mix, defaults.mix)
    };
  }

  function applyPreset(state, presetId) {
    const current = sanitizeState(state);
    const preset = PRESETS.find((p) => p.id === presetId);
    if (!preset) return current;
    return Object.assign({}, current, {
      presetId: preset.id,
      skyMood: preset.skyMood,
      mix: Object.assign({}, preset.mix)
    });
  }

  function getPlantStage(focusMinutes) {
    const mins = clamp(focusMinutes, 0, 100000);
    let stage = PLANT_STAGES[0];
    for (let i = 0; i < PLANT_STAGES.length; i++) {
      if (mins >= PLANT_STAGES[i].minMinutes) {
        stage = PLANT_STAGES[i];
      }
    }
    const nextStage = PLANT_STAGES[stage.index + 1] || null;
    const progress = nextStage
      ? clamp((mins - stage.minMinutes) / (nextStage.minMinutes - stage.minMinutes), 0, 1)
      : 1;

    return {
      index: stage.index,
      name: stage.name,
      description: stage.description,
      minMinutes: stage.minMinutes,
      nextMinutes: nextStage ? nextStage.minMinutes : null,
      progress
    };
  }

  function addFocusMinutes(state, deltaMinutes) {
    const current = sanitizeState(state);
    const delta = Number(deltaMinutes);
    if (!Number.isFinite(delta) || delta <= 0) return current;
    return Object.assign({}, current, {
      focusMinutes: clamp(current.focusMinutes + delta, 0, 100000)
    });
  }

  function drawBreakCard(currentIndex, rng) {
    const rand = typeof rng === 'function' ? rng : Math.random;
    const count = BREAK_CARDS.length;
    if (count === 0) return { index: -1, text: '' };
    if (count === 1) return { index: 0, text: BREAK_CARDS[0] };

    let nextIdx = Math.floor(clamp(rand(), 0, 0.999999) * count);
    if (nextIdx === currentIndex) {
      nextIdx = (nextIdx + 1) % count;
    }
    return {
      index: nextIdx,
      text: BREAK_CARDS[nextIdx]
    };
  }

  function pickMateNote(rng) {
    const rand = typeof rng === 'function' ? rng : Math.random;
    const idx = Math.floor(clamp(rand(), 0, 0.999999) * MATE_NOTES.length);
    return MATE_NOTES[idx];
  }

  function getBreathingPhase(elapsedSeconds) {
    const safeElapsed = Number.isFinite(elapsedSeconds) && elapsedSeconds >= 0 ? elapsedSeconds : 0;
    const cyclePos = safeElapsed % BREATHING_CYCLE_SECONDS;
    let cursor = 0;

    for (let i = 0; i < BREATHING_PHASES.length; i++) {
      const p = BREATHING_PHASES[i];
      if (cyclePos < cursor + p.seconds || i === BREATHING_PHASES.length - 1) {
        const phaseElapsed = cyclePos - cursor;
        const phaseProgress = clamp(phaseElapsed / p.seconds, 0, 1);
        const remainingSeconds = Math.max(1, Math.ceil(p.seconds - phaseElapsed));
        return {
          phase: p.id,
          label: p.label,
          phaseElapsed,
          phaseDuration: p.seconds,
          phaseProgress,
          remainingSeconds,
          cycleSeconds: BREATHING_CYCLE_SECONDS
        };
      }
      cursor += p.seconds;
    }

    return {
      phase: 'inhale',
      label: 'Inhalá',
      phaseElapsed: 0,
      phaseDuration: 4,
      phaseProgress: 0,
      remainingSeconds: 4,
      cycleSeconds: BREATHING_CYCLE_SECONDS
    };
  }

  function getDefaultStorage() {
    try {
      if (typeof globalThis !== 'undefined' && globalThis.localStorage) {
        return globalThis.localStorage;
      }
    } catch (_) {
      return null;
    }
    return null;
  }

  function loadState(storage) {
    const store = storage === undefined ? getDefaultStorage() : storage;
    if (!store || typeof store.getItem !== 'function') {
      return createDefaultState();
    }
    try {
      const raw = store.getItem(STORAGE_KEY);
      if (!raw) return createDefaultState();
      return sanitizeState(JSON.parse(raw));
    } catch (_) {
      return createDefaultState();
    }
  }

  function saveState(state, storage) {
    const store = storage === undefined ? getDefaultStorage() : storage;
    if (!store || typeof store.setItem !== 'function') {
      return false;
    }
    try {
      store.setItem(STORAGE_KEY, JSON.stringify(sanitizeState(state)));
      return true;
    } catch (_) {
      return false;
    }
  }

  function resetState(storage) {
    const store = storage === undefined ? getDefaultStorage() : storage;
    if (store && typeof store.removeItem === 'function') {
      try {
        store.removeItem(STORAGE_KEY);
      } catch (_) {
        // Ignore storage errors in restricted environments
      }
    }
    return createDefaultState();
  }

  return {
    STORAGE_KEY,
    CHANNEL_KEYS,
    DEFAULT_MIX,
    SKY_MOODS,
    PRESETS,
    PLANT_STAGES,
    BREAK_CARDS,
    MATE_NOTES,
    BREATHING_PHASES,
    BREATHING_CYCLE_SECONDS,
    clamp,
    createDefaultState,
    sanitizeState,
    applyPreset,
    getPlantStage,
    addFocusMinutes,
    drawBreakCard,
    pickMateNote,
    getBreathingPhase,
    loadState,
    saveState,
    resetState
  };
});
