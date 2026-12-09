(function (root, factory) {
  if (typeof module === 'object' && module.exports) {
    module.exports = factory();
  } else {
    root.RinconAudio = factory();
  }
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';

  // Warm lo-fi voicings (frequencies in Hz): Fmaj7, Em7, Dm9, Cmaj7
  const CHORD_VOICINGS = [
    [174.61, 220.0, 261.63, 329.63],
    [164.81, 196.0, 246.94, 293.66],
    [146.83, 174.61, 220.0, 261.63, 329.63],
    [130.81, 196.0, 246.94, 329.63]
  ];

  function clamp(v, min, max) {
    const n = Number(v);
    if (!Number.isFinite(n)) return min;
    return n < min ? min : (n > max ? max : n);
  }

  function createPinkNoiseBuffer(ctx, durationSec) {
    const sampleRate = ctx.sampleRate;
    const length = Math.floor(sampleRate * durationSec);
    const buffer = ctx.createBuffer(1, length, sampleRate);
    const data = buffer.getChannelData(0);

    let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (let i = 0; i < length; i++) {
      const white = Math.random() * 2 - 1;
      b0 = 0.99886 * b0 + white * 0.0555179;
      b1 = 0.99332 * b1 + white * 0.0750759;
      b2 = 0.96900 * b2 + white * 0.1538520;
      b3 = 0.86650 * b3 + white * 0.3104856;
      b4 = 0.55000 * b4 + white * 0.5329522;
      b5 = -0.7616 * b5 - white * 0.0168980;
      data[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.05;
      b6 = white * 0.115926;
    }
    return buffer;
  }

  function createVinylBuffer(ctx, durationSec) {
    const sampleRate = ctx.sampleRate;
    const length = Math.floor(sampleRate * durationSec);
    const buffer = ctx.createBuffer(1, length, sampleRate);
    const data = buffer.getChannelData(0);

    let last = 0;
    for (let i = 0; i < length; i++) {
      // Soft floor hiss
      const hiss = (Math.random() * 2 - 1) * 0.015;
      last = last * 0.85 + hiss * 0.15;
      let sample = last;
      // Occasional subtle crackle pop
      const r = Math.random();
      if (r < 0.00045) {
        sample += (Math.random() * 2 - 1) * (0.28 + Math.random() * 0.35);
      } else if (r < 0.0018) {
        sample += (Math.random() * 2 - 1) * 0.09;
      }
      data[i] = clamp(sample, -0.8, 0.8);
    }
    return buffer;
  }

  function createBrownNoiseBuffer(ctx, durationSec) {
    const sampleRate = ctx.sampleRate;
    const length = Math.floor(sampleRate * durationSec);
    const buffer = ctx.createBuffer(1, length, sampleRate);
    const data = buffer.getChannelData(0);
    let lastOut = 0;
    for (let i = 0; i < length; i++) {
      const white = Math.random() * 2 - 1;
      lastOut = (lastOut + 0.02 * white) / 1.02;
      data[i] = clamp(lastOut * 2.8, -1, 1);
    }
    return buffer;
  }

  function createAudioEngine() {
    let ctx = null;
    let masterGain = null;
    let compressor = null;
    let channelGains = null;
    let brownBuffer = null;

    let playing = false;
    let ducked = false;
    let masterVolume = 0.35;
    let mix = { rain: 0.22, drops: 0.15, vinyl: 0.42, chords: 0.48, thunder: 0 };

    let dropTimer = null;
    let chordTimer = null;
    let thunderTimer = null;
    let chordIndex = 0;

    function getEffectiveMaster() {
      const duckFactor = ducked ? 0.62 : 1.0;
      return clamp(masterVolume * duckFactor, 0, 1);
    }

    function isEffectivelySilent() {
      if (masterVolume <= 0.001) return true;
      return (
        mix.rain <= 0.001 &&
        mix.drops <= 0.001 &&
        mix.vinyl <= 0.001 &&
        mix.chords <= 0.001 &&
        mix.thunder <= 0.001
      );
    }

    function ensureContext() {
      if (ctx) return true;
      const AudioCtx = (typeof window !== 'undefined') && (window.AudioContext || window.webkitAudioContext);
      if (!AudioCtx) return false;

      ctx = new AudioCtx();

      compressor = ctx.createDynamicsCompressor();
      compressor.threshold.setValueAtTime(-18, ctx.currentTime);
      compressor.knee.setValueAtTime(22, ctx.currentTime);
      compressor.ratio.setValueAtTime(4, ctx.currentTime);
      compressor.attack.setValueAtTime(0.01, ctx.currentTime);
      compressor.release.setValueAtTime(0.25, ctx.currentTime);

      masterGain = ctx.createGain();
      masterGain.gain.setValueAtTime(0, ctx.currentTime);
      masterGain.connect(compressor);
      compressor.connect(ctx.destination);

      channelGains = {
        rain: ctx.createGain(),
        drops: ctx.createGain(),
        vinyl: ctx.createGain(),
        chords: ctx.createGain(),
        thunder: ctx.createGain()
      };

      Object.keys(channelGains).forEach((k) => {
        channelGains[k].gain.setValueAtTime(0, ctx.currentTime);
        channelGains[k].connect(masterGain);
      });

      // Continuous Rain loop
      const rainSrc = ctx.createBufferSource();
      rainSrc.buffer = createPinkNoiseBuffer(ctx, 4.0);
      rainSrc.loop = true;

      const rainHp = ctx.createBiquadFilter();
      rainHp.type = 'highpass';
      rainHp.frequency.setValueAtTime(140, ctx.currentTime);

      const rainLp = ctx.createBiquadFilter();
      rainLp.type = 'lowpass';
      rainLp.frequency.setValueAtTime(1150, ctx.currentTime);

      rainSrc.connect(rainHp);
      rainHp.connect(rainLp);
      rainLp.connect(channelGains.rain);
      rainSrc.start();

      // Continuous Vinyl crackle loop
      const vinylSrc = ctx.createBufferSource();
      vinylSrc.buffer = createVinylBuffer(ctx, 3.5);
      vinylSrc.loop = true;

      const vinylBp = ctx.createBiquadFilter();
      vinylBp.type = 'bandpass';
      vinylBp.frequency.setValueAtTime(2200, ctx.currentTime);
      vinylBp.Q.setValueAtTime(0.7, ctx.currentTime);

      vinylSrc.connect(vinylBp);
      vinylBp.connect(channelGains.vinyl);
      vinylSrc.start();

      // Pre-compute brown noise for distant thunder
      brownBuffer = createBrownNoiseBuffer(ctx, 5.0);

      applyGains(true);
      return true;
    }

    function applyGains(immediate) {
      if (!ctx || !masterGain || !channelGains) return;
      const now = ctx.currentTime;
      const tc = immediate ? 0.02 : 0.14;

      const targetMaster = playing ? getEffectiveMaster() : 0;
      masterGain.gain.setTargetAtTime(targetMaster, now, tc);

      // Gentle per-channel scaling so full sliders remain comfortable
      channelGains.rain.gain.setTargetAtTime(mix.rain * 0.52, now, tc);
      channelGains.drops.gain.setTargetAtTime(mix.drops * 0.45, now, tc);
      channelGains.vinyl.gain.setTargetAtTime(mix.vinyl * 0.42, now, tc);
      channelGains.chords.gain.setTargetAtTime(mix.chords * 0.36, now, tc);
      channelGains.thunder.gain.setTargetAtTime(mix.thunder * 0.55, now, tc);
    }

    function triggerDrop() {
      if (!playing || !ctx || ctx.state !== 'running' || mix.drops <= 0.01) return;
      const now = ctx.currentTime;
      const osc = ctx.createOscillator();
      const env = ctx.createGain();
      const baseFreq = 580 + Math.random() * 680;

      osc.type = 'sine';
      osc.frequency.setValueAtTime(baseFreq, now);
      osc.frequency.exponentialRampToValueAtTime(baseFreq * 1.48, now + 0.065);

      env.gain.setValueAtTime(0.0001, now);
      env.gain.linearRampToValueAtTime(0.11 + Math.random() * 0.08, now + 0.008);
      env.gain.exponentialRampToValueAtTime(0.0001, now + 0.14);

      osc.connect(env);
      if (typeof ctx.createStereoPanner === 'function') {
        const pan = ctx.createStereoPanner();
        pan.pan.setValueAtTime((Math.random() * 2 - 1) * 0.72, now);
        env.connect(pan);
        pan.connect(channelGains.drops);
      } else {
        env.connect(channelGains.drops);
      }

      osc.start(now);
      osc.stop(now + 0.16);
    }

    function triggerChord() {
      if (!playing || !ctx || ctx.state !== 'running' || mix.chords <= 0.01) return;
      const now = ctx.currentTime;
      const notes = CHORD_VOICINGS[chordIndex % CHORD_VOICINGS.length];
      chordIndex = (chordIndex + 1) % CHORD_VOICINGS.length;

      const filter = ctx.createBiquadFilter();
      filter.type = 'lowpass';
      filter.frequency.setValueAtTime(740, now);
      filter.Q.setValueAtTime(0.6, now);
      filter.connect(channelGains.chords);

      for (let i = 0; i < notes.length; i++) {
        const freq = notes[i];
        const osc = ctx.createOscillator();
        const env = ctx.createGain();
        osc.type = i === 0 ? 'sine' : 'triangle';
        // Slight organic detune
        osc.frequency.setValueAtTime(freq * (1 + (Math.random() - 0.5) * 0.003), now);

        const noteGain = 0.09 / Math.sqrt(notes.length);
        env.gain.setValueAtTime(0.0001, now);
        env.gain.linearRampToValueAtTime(noteGain, now + 1.6);
        env.gain.exponentialRampToValueAtTime(0.0001, now + 7.2);

        osc.connect(env);
        env.connect(filter);
        osc.start(now);
        osc.stop(now + 7.4);
      }
    }

    function triggerThunder() {
      if (!playing || !ctx || ctx.state !== 'running' || mix.thunder <= 0.01 || !brownBuffer) return;
      const now = ctx.currentTime;
      const src = ctx.createBufferSource();
      src.buffer = brownBuffer;

      const lp = ctx.createBiquadFilter();
      lp.type = 'lowpass';
      lp.frequency.setValueAtTime(95, now);
      lp.frequency.exponentialRampToValueAtTime(48, now + 4.2);

      const env = ctx.createGain();
      env.gain.setValueAtTime(0.0001, now);
      env.gain.linearRampToValueAtTime(0.45, now + 1.1);
      env.gain.exponentialRampToValueAtTime(0.0001, now + 4.8);

      src.connect(lp);
      lp.connect(env);
      env.connect(channelGains.thunder);

      src.start(now);
      src.stop(now + 4.9);
    }

    function clearSchedulers() {
      if (dropTimer) {
        clearTimeout(dropTimer);
        dropTimer = null;
      }
      if (chordTimer) {
        clearInterval(chordTimer);
        chordTimer = null;
      }
      if (thunderTimer) {
        clearTimeout(thunderTimer);
        thunderTimer = null;
      }
    }

    function scheduleNextDrop() {
      if (!playing) return;
      const delay = 420 + Math.random() * 1450;
      dropTimer = setTimeout(() => {
        triggerDrop();
        scheduleNextDrop();
      }, delay);
    }

    function scheduleNextThunder() {
      if (!playing) return;
      const delay = 16000 + Math.random() * 19000;
      thunderTimer = setTimeout(() => {
        triggerThunder();
        scheduleNextThunder();
      }, delay);
    }

    function startSchedulers() {
      clearSchedulers();
      scheduleNextDrop();
      triggerChord();
      chordTimer = setInterval(triggerChord, 7600);
      scheduleNextThunder();
    }

    function suspendIfNeeded() {
      if (!ctx) return;
      if (!playing || isEffectivelySilent()) {
        clearSchedulers();
        if (ctx.state === 'running') {
          ctx.suspend().catch(() => {});
        }
      }
    }

    function start() {
      if (!ensureContext()) return false;
      playing = true;
      if (isEffectivelySilent()) {
        applyGains(false);
        suspendIfNeeded();
        return true;
      }
      ctx.resume().then(() => {
        if (!playing) return;
        applyGains(false);
        startSchedulers();
      }).catch(() => {});
      return true;
    }

    function stop() {
      playing = false;
      clearSchedulers();
      if (!ctx) return;
      applyGains(false);
      // Allow short smooth fade-out before suspending AudioContext
      setTimeout(() => {
        if (!playing && ctx && ctx.state === 'running') {
          ctx.suspend().catch(() => {});
        }
      }, 220);
    }

    function toggle() {
      if (playing) {
        stop();
      } else {
        start();
      }
      return playing;
    }

    function setMasterVolume(vol) {
      masterVolume = clamp(vol, 0, 1);
      if (!ctx) return;
      applyGains(false);
      if (playing) {
        if (isEffectivelySilent()) {
          suspendIfNeeded();
        } else if (ctx.state === 'suspended') {
          ctx.resume().then(() => {
            if (playing) startSchedulers();
          }).catch(() => {});
        }
      }
    }

    function setMix(nextMix) {
      if (!nextMix || typeof nextMix !== 'object') return;
      mix = {
        rain: clamp(nextMix.rain, 0, 1),
        drops: clamp(nextMix.drops, 0, 1),
        vinyl: clamp(nextMix.vinyl, 0, 1),
        chords: clamp(nextMix.chords, 0, 1),
        thunder: clamp(nextMix.thunder, 0, 1)
      };
      if (!ctx) return;
      applyGains(false);
      if (playing) {
        if (isEffectivelySilent()) {
          suspendIfNeeded();
        } else if (ctx.state === 'suspended') {
          ctx.resume().then(() => {
            if (playing) startSchedulers();
          }).catch(() => {});
        }
      }
    }

    function setDucked(isDucked) {
      ducked = Boolean(isDucked);
      applyGains(false);
    }

    function playPurr() {
      if (!playing || !ctx || ctx.state !== 'running' || masterVolume <= 0.01) return false;
      const now = ctx.currentTime;
      const osc = ctx.createOscillator();
      const lfo = ctx.createOscillator();
      const lfoGain = ctx.createGain();
      const lp = ctx.createBiquadFilter();
      const env = ctx.createGain();

      osc.type = 'sawtooth';
      osc.frequency.setValueAtTime(92, now);

      lfo.type = 'sine';
      lfo.frequency.setValueAtTime(25, now);
      lfoGain.gain.setValueAtTime(0.06, now);

      lp.type = 'lowpass';
      lp.frequency.setValueAtTime(220, now);

      env.gain.setValueAtTime(0.0001, now);
      env.gain.linearRampToValueAtTime(0.11, now + 0.25);
      env.gain.linearRampToValueAtTime(0.09, now + 0.95);
      env.gain.exponentialRampToValueAtTime(0.0001, now + 1.45);

      lfo.connect(lfoGain);
      lfoGain.connect(env.gain);
      osc.connect(lp);
      lp.connect(env);
      env.connect(masterGain);

      osc.start(now);
      lfo.start(now);
      osc.stop(now + 1.5);
      lfo.stop(now + 1.5);
      return true;
    }

    function dispose() {
      playing = false;
      clearSchedulers();
      if (ctx) {
        ctx.close().catch(() => {});
        ctx = null;
      }
    }

    return {
      start,
      stop,
      toggle,
      isPlaying: () => playing,
      setMasterVolume,
      setMix,
      setDucked,
      playPurr,
      dispose
    };
  }

  return {
    CHORD_VOICINGS,
    createAudioEngine
  };
});
