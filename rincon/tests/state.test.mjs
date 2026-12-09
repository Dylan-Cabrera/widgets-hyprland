import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const State = require('../src/state.js');

test('createDefaultState returns gentle volume and valid defaults', () => {
  const s = State.createDefaultState();
  assert.equal(s.mode, 'foco');
  assert.equal(s.skyMood, 'auto');
  assert.equal(s.presetId, 'mate');
  assert.equal(s.masterVolume, 0.35);
  assert.equal(s.lampOn, true);
  assert.equal(s.focusMinutes, 0);
  assert.equal(Object.keys(s.mix).length, 5);
});

test('sanitizeState clamps numbers and rejects invalid enums', () => {
  const dirty = {
    mode: 'invalid',
    skyMood: 'mars',
    presetId: 'unknown',
    masterVolume: 99,
    lampOn: 'yes',
    focusMinutes: -50,
    lastCardIndex: 999,
    mix: { rain: -1, drops: 2, vinyl: NaN, chords: 0.5, thunder: 0.2 }
  };
  const clean = State.sanitizeState(dirty);
  assert.equal(clean.mode, 'foco');
  assert.equal(clean.skyMood, 'auto');
  assert.equal(clean.presetId, 'mate');
  assert.equal(clean.masterVolume, 1);
  assert.equal(clean.lampOn, true);
  assert.equal(clean.focusMinutes, 0);
  assert.equal(clean.lastCardIndex, -1);
  assert.equal(clean.mix.rain, 0);
  assert.equal(clean.mix.drops, 1);
  assert.equal(clean.mix.vinyl, 0);
  assert.equal(clean.mix.chords, 0.5);
  assert.equal(clean.mix.thunder, 0.2);
});

test('applyPreset applies all 4 presets cleanly', () => {
  assert.equal(State.PRESETS.length, 4);
  const base = State.createDefaultState();

  const lluvia = State.applyPreset(base, 'lluvia');
  assert.equal(lluvia.presetId, 'lluvia');
  assert.equal(lluvia.skyMood, 'lluvia');
  assert.ok(lluvia.mix.rain > 0.5);

  const silencio = State.applyPreset(lluvia, 'silencio');
  assert.equal(silencio.presetId, 'silencio');
  assert.deepEqual(silencio.mix, { rain: 0, drops: 0, vinyl: 0, chords: 0, thunder: 0 });

  const unknown = State.applyPreset(silencio, 'no-existe');
  assert.equal(unknown.presetId, 'silencio');
});

test('getPlantStage covers all 5 growth stages and addFocusMinutes accumulates safely', () => {
  assert.equal(State.getPlantStage(0).name, 'Semilla');
  assert.equal(State.getPlantStage(4.9).index, 0);
  assert.equal(State.getPlantStage(5).name, 'Brote');
  assert.equal(State.getPlantStage(20).name, 'Hoja nueva');
  assert.equal(State.getPlantStage(45).name, 'Pimpollo');
  assert.equal(State.getPlantStage(90).name, 'En flor');
  assert.equal(State.getPlantStage(500).progress, 1);

  let s = State.createDefaultState();
  s = State.addFocusMinutes(s, 6);
  assert.equal(s.focusMinutes, 6);
  assert.equal(State.getPlantStage(s.focusMinutes).name, 'Brote');
  s = State.addFocusMinutes(s, -10);
  assert.equal(s.focusMinutes, 6);
});

test('drawBreakCard avoids immediate repeat', () => {
  const first = State.drawBreakCard(-1, () => 0.0);
  assert.equal(first.index, 0);
  assert.ok(first.text.length > 10);

  const second = State.drawBreakCard(0, () => 0.0);
  assert.equal(second.index, 1);
  assert.notEqual(second.index, first.index);
});

test('getBreathingPhase follows 4-7-8 cycle accurately', () => {
  const p0 = State.getBreathingPhase(0);
  assert.equal(p0.phase, 'inhale');
  assert.equal(p0.label, 'Inhalá');
  assert.equal(p0.remainingSeconds, 4);

  const p5 = State.getBreathingPhase(5);
  assert.equal(p5.phase, 'hold');
  assert.equal(p5.label, 'Sostené');

  const p12 = State.getBreathingPhase(12);
  assert.equal(p12.phase, 'exhale');
  assert.equal(p12.label, 'Exhalá');

  const p19 = State.getBreathingPhase(19);
  assert.equal(p19.phase, 'inhale');
});

test('storage helpers handle normal, corrupted, throwing, and null storage', () => {
  const map = new Map();
  const mockStorage = {
    getItem: (k) => (map.has(k) ? map.get(k) : null),
    setItem: (k, v) => map.set(k, String(v)),
    removeItem: (k) => map.delete(k)
  };

  const modified = State.applyPreset(State.createDefaultState(), 'noche');
  assert.equal(State.saveState(modified, mockStorage), true);

  const loaded = State.loadState(mockStorage);
  assert.equal(loaded.presetId, 'noche');
  assert.equal(loaded.skyMood, 'madrugada');

  // Corrupted JSON fallback
  mockStorage.setItem(State.STORAGE_KEY, '{bad-json');
  const recovered = State.loadState(mockStorage);
  assert.equal(recovered.presetId, 'mate');

  // Throwing storage fallback
  const brokenStorage = {
    getItem: () => { throw new Error('denied'); },
    setItem: () => { throw new Error('quota'); },
    removeItem: () => { throw new Error('denied'); }
  };
  assert.equal(State.saveState(modified, brokenStorage), false);
  assert.equal(State.loadState(brokenStorage).presetId, 'mate');
  assert.equal(State.resetState(brokenStorage).focusMinutes, 0);

  // Null storage fallback
  assert.equal(State.saveState(modified, null), false);
  assert.equal(State.loadState(null).mode, 'foco');
});
