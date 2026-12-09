(function () {
  'use strict';

  const State = window.RinconState;
  const Sky = window.RinconSky;
  const Audio = window.RinconAudio;
  const Scene = window.RinconScene;

  if (!State || !Sky || !Audio || !Scene) return;

  const MIN_FRAME_MS = 1000 / 30;
  const MAX_DPR = 1.5;

  const els = {
    body: document.body,
    canvas: document.getElementById('scene-canvas'),
    plantPill: document.getElementById('plant-pill'),
    plantStageName: document.getElementById('plant-stage-name'),
    sceneHint: document.getElementById('scene-hint'),
    btnModeFoco: document.getElementById('btn-mode-foco'),
    btnModeRecreo: document.getElementById('btn-mode-recreo'),
    btnAudioToggle: document.getElementById('btn-audio-toggle'),
    playIcon: document.getElementById('play-icon'),
    playLabel: document.getElementById('play-label'),
    recreoPanel: document.getElementById('recreo-panel'),
    btnBreathToggle: document.getElementById('btn-breath-toggle'),
    breathOrb: document.getElementById('breath-orb'),
    breathCue: document.getElementById('breath-cue'),
    breathSec: document.getElementById('breath-sec'),
    btnNextCard: document.getElementById('btn-next-card'),
    breakCardText: document.getElementById('break-card-text'),
    presetsRow: document.getElementById('presets-row'),
    masterVolume: document.getElementById('master-volume'),
    masterVolumeVal: document.getElementById('master-volume-val'),
    skyMood: document.getElementById('sky-mood'),
    btnLamp: document.getElementById('btn-lamp'),
    btnMixerToggle: document.getElementById('btn-mixer-toggle'),
    mixerDrawer: document.getElementById('mixer-drawer'),
    btnReset: document.getElementById('btn-reset')
  };

  const ctx = els.canvas.getContext('2d');
  const audio = Audio.createAudioEngine();
  const reducedMotionQuery = window.matchMedia ? window.matchMedia('(prefers-reduced-motion: reduce)') : null;

  let appState = State.loadState();
  let layout = Scene.computeLayout(640, 400);
  let particles = Sky.createParticles(640, 400);
  let reducedMotion = reducedMotionQuery ? reducedMotionQuery.matches : false;

  let catAwakeTimer = 0;
  let mateToast = { text: '', alpha: 0, timer: 0 };
  let breathingActive = false;
  let breathingStartMs = 0;

  let rafId = null;
  let lastFrameMs = 0;
  let elapsedTime = 0;
  let focusAccumSec = 0;

  function persist() {
    State.saveState(appState);
  }

  function showToast(text) {
    mateToast = { text, alpha: 1, timer: 3.6 };
  }

  function resizeCanvas() {
    const rect = els.canvas.parentElement.getBoundingClientRect();
    const w = Math.max(260, Math.round(rect.width));
    const h = Math.max(190, Math.round(rect.height));
    const dpr = Math.min(window.devicePixelRatio || 1, MAX_DPR);

    els.canvas.width = Math.round(w * dpr);
    els.canvas.height = Math.round(h * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    layout = Scene.computeLayout(w, h);
    particles.width = w;
    particles.height = h;
  }

  function buildPresetButtons() {
    els.presetsRow.textContent = '';
    State.PRESETS.forEach((preset) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'preset-btn';
      btn.dataset.presetId = preset.id;
      btn.title = preset.hint;

      const title = document.createElement('span');
      title.className = 'preset-title';
      title.textContent = preset.label;

      const key = document.createElement('span');
      key.className = 'preset-key';
      key.textContent = 'Tecla ' + preset.key;

      btn.appendChild(title);
      btn.appendChild(key);

      btn.addEventListener('click', () => {
        selectPreset(preset.id);
      });

      els.presetsRow.appendChild(btn);
    });
  }

  function syncAudioFromState() {
    audio.setMasterVolume(appState.masterVolume);
    audio.setMix(appState.mix);
    audio.setDucked(appState.mode === 'recreo');
  }

  function syncUI() {
    els.body.dataset.mode = appState.mode;

    const isRecreo = appState.mode === 'recreo';
    els.btnModeFoco.classList.toggle('is-active', !isRecreo);
    els.btnModeFoco.setAttribute('aria-pressed', String(!isRecreo));
    els.btnModeRecreo.classList.toggle('is-active', isRecreo);
    els.btnModeRecreo.setAttribute('aria-pressed', String(isRecreo));
    els.recreoPanel.hidden = !isRecreo;

    const playing = audio.isPlaying();
    els.btnAudioToggle.classList.toggle('is-playing', playing);
    els.btnAudioToggle.setAttribute('aria-pressed', String(playing));
    els.playIcon.textContent = playing ? '❚❚' : '▶';
    els.playLabel.textContent = playing ? 'Pausar' : 'Sonido';

    // Plant badge
    const stage = State.getPlantStage(appState.focusMinutes);
    els.plantStageName.textContent = stage.name;
    els.plantPill.title = stage.description + ' (' + Math.floor(appState.focusMinutes) + ' min de foco)';

    // Presets
    const presetBtns = els.presetsRow.querySelectorAll('.preset-btn');
    presetBtns.forEach((btn) => {
      const active = btn.dataset.presetId === appState.presetId;
      btn.classList.toggle('is-active', active);
      btn.setAttribute('aria-pressed', String(active));
    });

    // Master volume
    const volPct = Math.round(appState.masterVolume * 100);
    els.masterVolume.value = String(volPct);
    els.masterVolumeVal.textContent = volPct + '%';

    // Sky mood
    els.skyMood.value = appState.skyMood;

    // Lamp
    els.btnLamp.classList.toggle('is-active', appState.lampOn);
    els.btnLamp.setAttribute('aria-pressed', String(appState.lampOn));

    // Mixer
    els.mixerDrawer.hidden = !appState.mixerOpen;
    els.btnMixerToggle.classList.toggle('is-active', appState.mixerOpen);
    els.btnMixerToggle.setAttribute('aria-expanded', String(appState.mixerOpen));

    State.CHANNEL_KEYS.forEach((ch) => {
      const pct = Math.round(appState.mix[ch] * 100);
      const input = els.mixerDrawer.querySelector('input[data-channel="' + ch + '"]');
      const label = document.getElementById('val-' + ch);
      if (input) input.value = String(pct);
      if (label) label.textContent = pct + '%';
    });

    // Break card
    if (appState.lastCardIndex < 0) {
      const drawn = State.drawBreakCard(-1);
      appState.lastCardIndex = drawn.index;
      els.breakCardText.textContent = drawn.text;
    } else {
      els.breakCardText.textContent = State.BREAK_CARDS[appState.lastCardIndex] || State.BREAK_CARDS[0];
    }
  }

  function setMode(mode) {
    appState.mode = mode === 'recreo' ? 'recreo' : 'foco';
    if (appState.mode === 'foco') {
      stopBreathing();
    }
    syncAudioFromState();
    syncUI();
    persist();
  }

  function selectPreset(presetId) {
    appState = State.applyPreset(appState, presetId);
    if (presetId === 'silencio' && audio.isPlaying()) {
      audio.stop();
    }
    syncAudioFromState();
    syncUI();
    persist();
  }

  function toggleAudio() {
    if (appState.presetId === 'silencio' && !audio.isPlaying()) {
      // If user hits Play while on Silencio, gently switch to Mate y código
      appState = State.applyPreset(appState, 'mate');
    }
    syncAudioFromState();
    audio.toggle();
    syncUI();
    persist();
  }

  function toggleLamp() {
    appState.lampOn = !appState.lampOn;
    syncUI();
    persist();
  }

  function toggleMixer() {
    appState.mixerOpen = !appState.mixerOpen;
    syncUI();
    persist();
  }

  function nextBreakCard() {
    const drawn = State.drawBreakCard(appState.lastCardIndex);
    appState.lastCardIndex = drawn.index;
    els.breakCardText.textContent = drawn.text;
    persist();
  }

  function startBreathing() {
    breathingActive = true;
    breathingStartMs = performance.now();
    els.btnBreathToggle.textContent = 'Detener';
  }

  function stopBreathing() {
    breathingActive = false;
    els.btnBreathToggle.textContent = 'Empezar';
    els.breathCue.textContent = 'Listo';
    els.breathSec.textContent = '4 · 7 · 8';
    els.breathOrb.style.transform = 'scale(0.86)';
  }

  function updateBreathingUI(nowMs) {
    if (!breathingActive || appState.mode !== 'recreo') return;
    const elapsedSec = (nowMs - breathingStartMs) / 1000;
    const b = State.getBreathingPhase(elapsedSec);
    els.breathCue.textContent = b.label;
    els.breathSec.textContent = b.remainingSeconds + 's';

    let scale = 0.86;
    if (b.phase === 'inhale') {
      scale = 0.82 + b.phaseProgress * 0.42;
    } else if (b.phase === 'hold') {
      scale = 1.24;
    } else {
      scale = 1.24 - b.phaseProgress * 0.42;
    }
    els.breathOrb.style.transform = 'scale(' + scale.toFixed(3) + ')';
  }

  function getCanvasCoords(event) {
    const rect = els.canvas.getBoundingClientRect();
    return {
      x: event.clientX - rect.left,
      y: event.clientY - rect.top
    };
  }

  function handleCanvasClick(event) {
    const pt = getCanvasCoords(event);
    const hit = Scene.hitTest(layout, pt.x, pt.y);
    if (!hit) return;

    if (hit === 'mate') {
      Sky.spawnSteamBurst(particles, layout.mate.x, layout.mate.y - 24, 5);
      showToast(State.pickMateNote());
    } else if (hit === 'cat') {
      catAwakeTimer = 3.2;
      Sky.spawnHeart(particles, layout.cat.x + 14, layout.cat.y - 30);
      audio.playPurr();
    } else if (hit === 'lamp') {
      toggleLamp();
    } else if (hit === 'plant') {
      const stage = State.getPlantStage(appState.focusMinutes);
      showToast(stage.name + ': ' + stage.description);
    } else if (hit === 'window') {
      const isRaining = appState.skyMood === 'lluvia' || appState.mix.rain >= 0.35;
      if (isRaining) {
        Sky.spawnGlassDrop(particles, pt.x, pt.y);
      } else {
        Sky.spawnShootingStar(particles, pt.x, pt.y);
      }
    }
  }

  function handleCanvasMove(event) {
    const pt = getCanvasCoords(event);
    const hit = Scene.hitTest(layout, pt.x, pt.y);
    els.canvas.style.cursor = hit ? 'pointer' : 'default';
  }

  function step(nowMs) {
    if (document.hidden) {
      rafId = null;
      return;
    }

    rafId = requestAnimationFrame(step);

    if (lastFrameMs && (nowMs - lastFrameMs) < MIN_FRAME_MS) {
      return;
    }

    const dt = lastFrameMs ? Math.min(0.1, (nowMs - lastFrameMs) / 1000) : 0.033;
    lastFrameMs = nowMs;
    elapsedTime += dt;

    if (catAwakeTimer > 0) {
      catAwakeTimer = Math.max(0, catAwakeTimer - dt);
    }

    if (mateToast.timer > 0) {
      mateToast.timer -= dt;
      mateToast.alpha = mateToast.timer < 0.7 ? Math.max(0, mateToast.timer / 0.7) : 1;
    }

    // Quietly accumulate focus minutes in Foco mode
    if (appState.mode === 'foco') {
      focusAccumSec += dt;
      if (focusAccumSec >= 15) {
        const prevStage = State.getPlantStage(appState.focusMinutes).index;
        appState = State.addFocusMinutes(appState, focusAccumSec / 60);
        focusAccumSec = 0;
        const nextStage = State.getPlantStage(appState.focusMinutes);
        if (nextStage.index !== prevStage) {
          showToast('Tu planta pasó a: ' + nextStage.name);
        }
        els.plantStageName.textContent = nextStage.name;
        els.plantPill.title = nextStage.description + ' (' + Math.floor(appState.focusMinutes) + ' min de foco)';
        persist();
      }
    }

    const rainIntensity = appState.skyMood === 'lluvia'
      ? Math.max(0.65, appState.mix.rain)
      : appState.mix.rain;

    Sky.stepParticles(particles, dt, {
      rainIntensity,
      reducedMotion,
      winX: layout.win.x,
      winY: layout.win.y,
      winW: layout.win.w,
      winH: layout.win.h,
      mateX: layout.mate.x,
      mateY: layout.mate.y - 25
    });

    const now = new Date();
    const hour = now.getHours() + now.getMinutes() / 60;
    const stage = State.getPlantStage(appState.focusMinutes);

    Scene.renderScene(ctx, layout, {
      hour,
      skyMood: appState.skyMood,
      lampOn: appState.lampOn,
      plantStageIndex: stage.index,
      catAwakeTimer,
      mateToast,
      particles,
      time: elapsedTime,
      reducedMotion
    });

    updateBreathingUI(nowMs);
  }

  function startLoop() {
    if (rafId !== null || document.hidden) return;
    lastFrameMs = performance.now();
    rafId = requestAnimationFrame(step);
  }

  function bindEvents() {
    els.btnModeFoco.addEventListener('click', () => setMode('foco'));
    els.btnModeRecreo.addEventListener('click', () => setMode('recreo'));
    els.btnAudioToggle.addEventListener('click', toggleAudio);
    els.btnLamp.addEventListener('click', toggleLamp);
    els.btnMixerToggle.addEventListener('click', toggleMixer);
    els.btnNextCard.addEventListener('click', nextBreakCard);

    els.btnBreathToggle.addEventListener('click', () => {
      if (breathingActive) {
        stopBreathing();
      } else {
        startBreathing();
      }
    });

    els.masterVolume.addEventListener('input', () => {
      appState.masterVolume = State.clamp(Number(els.masterVolume.value) / 100, 0, 1);
      els.masterVolumeVal.textContent = Math.round(appState.masterVolume * 100) + '%';
      syncAudioFromState();
      persist();
    });

    els.skyMood.addEventListener('change', () => {
      appState.skyMood = els.skyMood.value;
      persist();
    });

    els.mixerDrawer.addEventListener('input', (e) => {
      const target = e.target;
      if (!target || !target.dataset || !target.dataset.channel) return;
      const ch = target.dataset.channel;
      const val = State.clamp(Number(target.value) / 100, 0, 1);
      appState.mix[ch] = val;
      appState.presetId = 'custom';
      const label = document.getElementById('val-' + ch);
      if (label) label.textContent = Math.round(val * 100) + '%';
      syncAudioFromState();
      syncUI();
      persist();
    });

    els.btnReset.addEventListener('click', () => {
      audio.stop();
      stopBreathing();
      appState = State.resetState();
      syncAudioFromState();
      syncUI();
      showToast('Rincón reiniciado.');
    });

    els.canvas.addEventListener('click', handleCanvasClick);
    els.canvas.addEventListener('mousemove', handleCanvasMove);

    window.addEventListener('resize', resizeCanvas);

    document.addEventListener('visibilitychange', () => {
      if (document.hidden) {
        if (rafId !== null) {
          cancelAnimationFrame(rafId);
          rafId = null;
        }
      } else {
        startLoop();
      }
    });

    if (reducedMotionQuery && typeof reducedMotionQuery.addEventListener === 'function') {
      reducedMotionQuery.addEventListener('change', (e) => {
        reducedMotion = e.matches;
      });
    }

    document.addEventListener('keydown', (e) => {
      if (e.metaKey || e.ctrlKey || e.altKey) return;
      const tag = (e.target && e.target.tagName) ? e.target.tagName.toLowerCase() : '';
      if (tag === 'input' || tag === 'select' || tag === 'textarea') return;

      if (e.code === 'Space') {
        if (tag === 'button') return;
        e.preventDefault();
        toggleAudio();
      } else if (e.key === 'r' || e.key === 'R') {
        setMode(appState.mode === 'recreo' ? 'foco' : 'recreo');
      } else if (e.key === 'l' || e.key === 'L') {
        toggleLamp();
      } else if (e.key === 'm' || e.key === 'M') {
        toggleMixer();
      } else if (e.key >= '1' && e.key <= '4') {
        const idx = Number(e.key) - 1;
        if (State.PRESETS[idx]) {
          selectPreset(State.PRESETS[idx].id);
        }
      }
    });
  }

  // Initialize
  buildPresetButtons();
  resizeCanvas();
  syncAudioFromState();
  syncUI();
  bindEvents();
  startLoop();
})();
