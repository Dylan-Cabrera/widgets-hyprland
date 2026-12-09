import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const Sky = require('../src/sky.js');

const HEX_RE = /^#[0-9a-f]{6}$/i;

test('normalizeHour wraps negative and >24 values', () => {
  assert.equal(Sky.normalizeHour(25), 1);
  assert.equal(Sky.normalizeHour(-2), 22);
  assert.equal(Sky.normalizeHour(NaN), 22);
});

test('getSkyPalette returns valid hex colors and bounded alphas across 24h and moods', () => {
  for (let h = 0; h < 24; h += 2) {
    const p = Sky.getSkyPalette(h, 'auto');
    assert.match(p.top, HEX_RE);
    assert.match(p.mid, HEX_RE);
    assert.match(p.bottom, HEX_RE);
    assert.ok(p.starAlpha >= 0 && p.starAlpha <= 1);
    assert.ok(p.cloudAlpha >= 0 && p.cloudAlpha <= 1);
  }

  const night = Sky.getSkyPalette(2, 'auto');
  const noon = Sky.getSkyPalette(12, 'auto');
  assert.ok(night.starAlpha > 0.7);
  assert.equal(night.celestial, 'moon');
  assert.equal(noon.starAlpha, 0);
  assert.equal(noon.celestial, 'sun');

  const lluvia = Sky.getSkyPalette(12, 'lluvia');
  assert.equal(lluvia.isRainingMood, true);
  assert.ok(lluvia.cloudAlpha > noon.cloudAlpha);

  const atardecer = Sky.getSkyPalette(3, 'atardecer');
  assert.equal(atardecer.mood, 'atardecer');
  assert.match(atardecer.bottom, HEX_RE);

  const madrugada = Sky.getSkyPalette(14, 'madrugada');
  assert.equal(madrugada.mood, 'madrugada');
  assert.ok(madrugada.starAlpha > 0.7);
});

test('particle pools stay strictly bounded under heavy spawning and large dt', () => {
  const p = Sky.createParticles(400, 300, () => 0.5);
  assert.equal(p.stars.length, Sky.MAX_STARS);

  for (let i = 0; i < 60; i++) {
    Sky.spawnGlassDrop(p, 100, 50, () => 0.5);
    Sky.spawnShootingStar(p, 100, 50, () => 0.5);
    Sky.spawnSteamBurst(p, 200, 200, 6, () => 0.5);
    Sky.spawnHeart(p, 300, 200, () => 0.5);
  }

  assert.ok(p.glassDrops.length <= Sky.MAX_GLASS_DROPS);
  assert.ok(p.shootingStars.length <= Sky.MAX_SHOOTING_STARS);
  assert.ok(p.steam.length <= Sky.MAX_STEAM_PUFFS);
  assert.ok(p.hearts.length <= Sky.MAX_HEARTS);

  // Huge dt (e.g. tab resume) must be clamped and rain must remain bounded
  Sky.stepParticles(p, 120, {
    rainIntensity: 1,
    reducedMotion: false,
    winX: 20,
    winY: 20,
    winW: 300,
    winH: 180,
    mateX: 200,
    mateY: 210,
    rng: () => 0.5
  });
  assert.ok(p.rain.length <= Sky.MAX_RAIN_DROPS);
  assert.ok(p.rain.length > 0);

  // Reduced motion shrinks active rain count
  Sky.stepParticles(p, 0.033, {
    rainIntensity: 1,
    reducedMotion: true,
    winX: 20,
    winY: 20,
    winW: 300,
    winH: 180,
    rng: () => 0.5
  });
  assert.ok(p.rain.length <= 18);
});
