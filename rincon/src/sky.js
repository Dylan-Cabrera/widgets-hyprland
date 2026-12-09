(function (root, factory) {
  if (typeof module === 'object' && module.exports) {
    module.exports = factory();
  } else {
    root.RinconSky = factory();
  }
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  'use strict';

  const MAX_RAIN_DROPS = 90;
  const MAX_GLASS_DROPS = 18;
  const MAX_STARS = 45;
  const MAX_STEAM_PUFFS = 16;
  const MAX_SHOOTING_STARS = 3;
  const MAX_HEARTS = 6;

  // 24-hour palette keyframes (sorted by hour, wraps around 24)
  const SKY_KEYFRAMES = [
    {
      hour: 0,
      top: '#090d1a',
      mid: '#121930',
      bottom: '#1d2742',
      starAlpha: 0.95,
      cloudAlpha: 0.14,
      celestial: 'moon'
    },
    {
      hour: 5,
      top: '#161b33',
      mid: '#312c4d',
      bottom: '#6f4c5b',
      starAlpha: 0.45,
      cloudAlpha: 0.22,
      celestial: 'moon'
    },
    {
      hour: 7,
      top: '#2e4a73',
      mid: '#6c7c9e',
      bottom: '#e5a87a',
      starAlpha: 0.05,
      cloudAlpha: 0.3,
      celestial: 'sun'
    },
    {
      hour: 12,
      top: '#326799',
      mid: '#5f96bf',
      bottom: '#a9cde0',
      starAlpha: 0.0,
      cloudAlpha: 0.32,
      celestial: 'sun'
    },
    {
      hour: 17,
      top: '#2d4b73',
      mid: '#7f6278',
      bottom: '#e89463',
      starAlpha: 0.08,
      cloudAlpha: 0.28,
      celestial: 'sun'
    },
    {
      hour: 19.5,
      top: '#181e3b',
      mid: '#453559',
      bottom: '#b8645c',
      starAlpha: 0.48,
      cloudAlpha: 0.24,
      celestial: 'moon'
    },
    {
      hour: 21.5,
      top: '#0c1122',
      mid: '#171f38',
      bottom: '#26304c',
      starAlpha: 0.88,
      cloudAlpha: 0.16,
      celestial: 'moon'
    }
  ];

  function clamp(v, min, max) {
    const n = Number(v);
    if (!Number.isFinite(n)) return min;
    return n < min ? min : (n > max ? max : n);
  }

  function lerp(a, b, t) {
    return a + (b - a) * t;
  }

  function hexToRgb(hex) {
    const clean = String(hex).replace('#', '');
    const int = parseInt(clean, 16);
    return {
      r: (int >> 16) & 255,
      g: (int >> 8) & 255,
      b: int & 255
    };
  }

  function rgbToHex(r, g, b) {
    const toHex = (c) => Math.round(clamp(c, 0, 255)).toString(16).padStart(2, '0');
    return '#' + toHex(r) + toHex(g) + toHex(b);
  }

  function lerpColor(hexA, hexB, t) {
    const a = hexToRgb(hexA);
    const b = hexToRgb(hexB);
    const k = clamp(t, 0, 1);
    return rgbToHex(
      lerp(a.r, b.r, k),
      lerp(a.g, b.g, k),
      lerp(a.b, b.b, k)
    );
  }

  function normalizeHour(hour) {
    const n = Number(hour);
    if (!Number.isFinite(n)) return 22;
    return ((n % 24) + 24) % 24;
  }

  function interpolateSkyAtHour(hour) {
    const h = normalizeHour(hour);
    let prev = SKY_KEYFRAMES[SKY_KEYFRAMES.length - 1];
    let next = SKY_KEYFRAMES[0];

    for (let i = 0; i < SKY_KEYFRAMES.length; i++) {
      const kf = SKY_KEYFRAMES[i];
      if (kf.hour <= h) {
        prev = kf;
        next = SKY_KEYFRAMES[(i + 1) % SKY_KEYFRAMES.length];
      }
    }

    const span = next.hour > prev.hour
      ? next.hour - prev.hour
      : (24 - prev.hour) + next.hour;
    const offset = h >= prev.hour ? h - prev.hour : (24 - prev.hour) + h;
    const t = span > 0 ? clamp(offset / span, 0, 1) : 0;

    return {
      hour: h,
      top: lerpColor(prev.top, next.top, t),
      mid: lerpColor(prev.mid, next.mid, t),
      bottom: lerpColor(prev.bottom, next.bottom, t),
      starAlpha: clamp(lerp(prev.starAlpha, next.starAlpha, t), 0, 1),
      cloudAlpha: clamp(lerp(prev.cloudAlpha, next.cloudAlpha, t), 0, 1),
      celestial: (h >= 6.5 && h < 19) ? 'sun' : 'moon'
    };
  }

  function getSkyPalette(hour, mood) {
    const m = mood || 'auto';
    if (m === 'atardecer') {
      const p = interpolateSkyAtHour(18.6);
      return Object.assign({}, p, { mood: 'atardecer', isRainingMood: false });
    }
    if (m === 'madrugada') {
      const p = interpolateSkyAtHour(2.0);
      return Object.assign({}, p, { mood: 'madrugada', isRainingMood: false });
    }
    if (m === 'lluvia') {
      const base = interpolateSkyAtHour(hour);
      return {
        hour: base.hour,
        mood: 'lluvia',
        top: lerpColor(base.top, '#141c28', 0.65),
        mid: lerpColor(base.mid, '#243140', 0.65),
        bottom: lerpColor(base.bottom, '#3a4b5c', 0.6),
        starAlpha: base.starAlpha * 0.15,
        cloudAlpha: clamp(base.cloudAlpha + 0.35, 0, 0.85),
        celestial: base.celestial,
        isRainingMood: true
      };
    }

    const autoPalette = interpolateSkyAtHour(hour);
    return Object.assign({}, autoPalette, { mood: 'auto', isRainingMood: false });
  }

  function createParticles(width, height, rng) {
    const rand = typeof rng === 'function' ? rng : Math.random;
    const w = Math.max(100, Number(width) || 400);
    const h = Math.max(100, Number(height) || 300);

    const stars = [];
    for (let i = 0; i < MAX_STARS; i++) {
      stars.push({
        x: rand() * w,
        y: rand() * h * 0.72,
        r: 0.7 + rand() * 1.4,
        phase: rand() * Math.PI * 2,
        speed: 0.8 + rand() * 1.6
      });
    }

    return {
      width: w,
      height: h,
      stars,
      rain: [],
      glassDrops: [],
      steam: [],
      shootingStars: [],
      hearts: [],
      steamTimer: 0
    };
  }

  function spawnGlassDrop(particles, x, y, rng) {
    if (!particles || !Array.isArray(particles.glassDrops)) return;
    const rand = typeof rng === 'function' ? rng : Math.random;
    if (particles.glassDrops.length >= MAX_GLASS_DROPS) {
      particles.glassDrops.shift();
    }
    particles.glassDrops.push({
      x: Number(x) || 0,
      y: Number(y) || 0,
      r: 2.2 + rand() * 2.2,
      vy: 14 + rand() * 22,
      wobble: rand() * Math.PI * 2,
      alpha: 0.85
    });
  }

  function spawnShootingStar(particles, x, y, rng) {
    if (!particles || !Array.isArray(particles.shootingStars)) return;
    const rand = typeof rng === 'function' ? rng : Math.random;
    if (particles.shootingStars.length >= MAX_SHOOTING_STARS) {
      particles.shootingStars.shift();
    }
    const dir = rand() > 0.3 ? 1 : -1;
    particles.shootingStars.push({
      x: Number(x) || 80,
      y: Number(y) || 60,
      vx: dir * (190 + rand() * 90),
      vy: 75 + rand() * 50,
      life: 0,
      maxLife: 0.65 + rand() * 0.35
    });
  }

  function spawnSteamBurst(particles, x, y, count, rng) {
    if (!particles || !Array.isArray(particles.steam)) return;
    const rand = typeof rng === 'function' ? rng : Math.random;
    const n = Math.min(Math.max(1, Number(count) || 1), 6);
    for (let i = 0; i < n; i++) {
      if (particles.steam.length >= MAX_STEAM_PUFFS) {
        particles.steam.shift();
      }
      particles.steam.push({
        x: (Number(x) || 0) + (rand() - 0.5) * 14,
        y: (Number(y) || 0) + (rand() - 0.5) * 4,
        vx: (rand() - 0.5) * 8,
        vy: -(12 + rand() * 14),
        r: 3 + rand() * 3.5,
        life: 0,
        maxLife: 1.6 + rand() * 1.1
      });
    }
  }

  function spawnHeart(particles, x, y, rng) {
    if (!particles || !Array.isArray(particles.hearts)) return;
    const rand = typeof rng === 'function' ? rng : Math.random;
    if (particles.hearts.length >= MAX_HEARTS) {
      particles.hearts.shift();
    }
    particles.hearts.push({
      x: (Number(x) || 0) + (rand() - 0.5) * 12,
      y: Number(y) || 0,
      vx: (rand() - 0.5) * 14,
      vy: -(22 + rand() * 12),
      life: 0,
      maxLife: 1.4
    });
  }

  function stepParticles(particles, rawDt, opts) {
    if (!particles) return;
    const options = opts || {};
    const dt = clamp(rawDt, 0, 0.1);
    const rand = typeof options.rng === 'function' ? options.rng : Math.random;
    const reducedMotion = Boolean(options.reducedMotion);
    const rainIntensity = clamp(options.rainIntensity !== undefined ? options.rainIntensity : 0, 0, 1);

    const winX = Number(options.winX) || 0;
    const winY = Number(options.winY) || 0;
    const winW = Math.max(40, Number(options.winW) || particles.width);
    const winH = Math.max(40, Number(options.winH) || particles.height);

    // 1. Raindrops inside window bounds
    const targetRain = reducedMotion
      ? Math.floor(rainIntensity * 18)
      : Math.floor(rainIntensity * MAX_RAIN_DROPS);

    while (particles.rain.length < targetRain && particles.rain.length < MAX_RAIN_DROPS) {
      particles.rain.push({
        x: winX + rand() * winW,
        y: winY + rand() * winH,
        len: 7 + rand() * 10,
        speed: 190 + rand() * 140,
        alpha: 0.25 + rand() * 0.45
      });
    }
    if (particles.rain.length > targetRain) {
      particles.rain.length = targetRain;
    }

    const motionScale = reducedMotion ? 0.25 : 1;
    for (let i = 0; i < particles.rain.length; i++) {
      const d = particles.rain[i];
      d.y += d.speed * dt * motionScale;
      d.x -= d.speed * 0.14 * dt * motionScale;
      if (d.y > winY + winH || d.x < winX - 10) {
        d.x = winX + rand() * (winW + 20);
        d.y = winY - d.len;
      }
    }

    // 2. Glass droplets sliding down
    for (let i = particles.glassDrops.length - 1; i >= 0; i--) {
      const g = particles.glassDrops[i];
      g.wobble += dt * 3;
      g.y += g.vy * dt * motionScale;
      g.x += Math.sin(g.wobble) * 4 * dt * motionScale;
      g.alpha -= dt * 0.08;
      if (g.y > winY + winH + 6 || g.alpha <= 0.02) {
        particles.glassDrops.splice(i, 1);
      }
    }

    // 3. Ambient mate steam
    if (options.mateX !== undefined && options.mateY !== undefined) {
      particles.steamTimer = (particles.steamTimer || 0) + dt;
      const interval = reducedMotion ? 1.1 : 0.42;
      if (particles.steamTimer >= interval) {
        particles.steamTimer = 0;
        spawnSteamBurst(particles, options.mateX, options.mateY, 1, rand);
      }
    }

    for (let i = particles.steam.length - 1; i >= 0; i--) {
      const s = particles.steam[i];
      s.life += dt;
      s.x += (s.vx + Math.sin(s.life * 3) * 6) * dt * motionScale;
      s.y += s.vy * dt * motionScale;
      s.r += dt * 2.2;
      if (s.life >= s.maxLife) {
        particles.steam.splice(i, 1);
      }
    }

    // 4. Shooting stars
    for (let i = particles.shootingStars.length - 1; i >= 0; i--) {
      const st = particles.shootingStars[i];
      st.life += dt;
      st.x += st.vx * dt;
      st.y += st.vy * dt;
      if (st.life >= st.maxLife) {
        particles.shootingStars.splice(i, 1);
      }
    }

    // 5. Cat hearts
    for (let i = particles.hearts.length - 1; i >= 0; i--) {
      const ht = particles.hearts[i];
      ht.life += dt;
      ht.x += ht.vx * dt;
      ht.y += ht.vy * dt;
      if (ht.life >= ht.maxLife) {
        particles.hearts.splice(i, 1);
      }
    }
  }

  return {
    MAX_RAIN_DROPS,
    MAX_GLASS_DROPS,
    MAX_STARS,
    MAX_STEAM_PUFFS,
    MAX_SHOOTING_STARS,
    MAX_HEARTS,
    SKY_KEYFRAMES,
    hexToRgb,
    rgbToHex,
    lerpColor,
    normalizeHour,
    getSkyPalette,
    createParticles,
    spawnGlassDrop,
    spawnShootingStar,
    spawnSteamBurst,
    spawnHeart,
    stepParticles
  };
});
