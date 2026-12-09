(function (root, factory) {
  if (typeof module === 'object' && module.exports) {
    module.exports = factory(require('./sky.js'));
  } else {
    root.RinconScene = factory(root.RinconSky);
  }
})(typeof globalThis !== 'undefined' ? globalThis : this, function (Sky) {
  'use strict';

  function roundRectPath(ctx, x, y, w, h, r) {
    const radius = Math.min(r, w / 2, h / 2);
    ctx.beginPath();
    ctx.moveTo(x + radius, y);
    ctx.arcTo(x + w, y, x + w, y + h, radius);
    ctx.arcTo(x + w, y + h, x, y + h, radius);
    ctx.arcTo(x, y + h, x, y, radius);
    ctx.arcTo(x, y, x + w, y, radius);
    ctx.closePath();
  }

  function computeLayout(w, h) {
    const padX = Math.max(18, w * 0.075);
    const deskY = Math.round(h * 0.72);
    const deskH = h - deskY;

    const winW = Math.min(w - padX * 2, Math.max(180, w * 0.76));
    const winH = Math.max(120, Math.min(deskY - 28, h * 0.58));
    const winX = Math.round((w - winW) / 2);
    const winY = Math.round(Math.max(14, (deskY - winH) * 0.45));

    const lampX = Math.round(w * 0.14);
    const lampY = deskY + 4;

    const plantX = Math.round(w * 0.34);
    const plantY = deskY + 6;

    const mateX = Math.round(w * 0.58);
    const mateY = deskY + 10;

    const catX = Math.round(w * 0.80);
    const catY = deskY + 14;

    const hitboxes = {
      mate: { x: mateX - 24, y: mateY - 46, w: 48, h: 52 },
      cat: { x: catX - 42, y: catY - 36, w: 84, h: 48 },
      lamp: { x: lampX - 30, y: lampY - 108, w: 68, h: 112 },
      plant: { x: plantX - 26, y: plantY - 76, w: 52, h: 80 },
      window: { x: winX, y: winY, w: winW, h: winH }
    };

    return {
      w,
      h,
      deskY,
      deskH,
      win: { x: winX, y: winY, w: winW, h: winH },
      lamp: { x: lampX, y: lampY },
      plant: { x: plantX, y: plantY },
      mate: { x: mateX, y: mateY },
      cat: { x: catX, y: catY },
      hitboxes
    };
  }

  function hitTest(layout, x, y) {
    if (!layout || !layout.hitboxes) return null;
    const order = ['mate', 'cat', 'lamp', 'plant', 'window'];
    for (let i = 0; i < order.length; i++) {
      const id = order[i];
      const b = layout.hitboxes[id];
      if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
        return id;
      }
    }
    return null;
  }

  function drawSky(ctx, win, palette, particles, time) {
    ctx.save();
    roundRectPath(ctx, win.x, win.y, win.w, win.h, 10);
    ctx.clip();

    // Sky gradient
    const grad = ctx.createLinearGradient(0, win.y, 0, win.y + win.h);
    grad.addColorStop(0, palette.top);
    grad.addColorStop(0.58, palette.mid);
    grad.addColorStop(1, palette.bottom);
    ctx.fillStyle = grad;
    ctx.fillRect(win.x, win.y, win.w, win.h);

    // Stars
    if (palette.starAlpha > 0.03 && particles && particles.stars) {
      for (let i = 0; i < particles.stars.length; i++) {
        const s = particles.stars[i];
        const sx = win.x + (s.x % win.w);
        const sy = win.y + (s.y % (win.h * 0.72));
        const twinkle = 0.55 + 0.45 * Math.sin(time * s.speed + s.phase);
        ctx.fillStyle = 'rgba(248, 244, 228, ' + (palette.starAlpha * twinkle).toFixed(3) + ')';
        ctx.beginPath();
        ctx.arc(sx, sy, s.r, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // Moon or sun
    const celX = win.x + win.w * 0.76;
    const celY = win.y + win.h * 0.24;
    if (palette.celestial === 'moon') {
      const halo = ctx.createRadialGradient(celX, celY, 4, celX, celY, 34);
      halo.addColorStop(0, 'rgba(246, 238, 206, 0.34)');
      halo.addColorStop(1, 'rgba(246, 238, 206, 0)');
      ctx.fillStyle = halo;
      ctx.beginPath();
      ctx.arc(celX, celY, 34, 0, Math.PI * 2);
      ctx.fill();

      ctx.fillStyle = '#f5ecd0';
      ctx.beginPath();
      ctx.arc(celX, celY, 11, 0, Math.PI * 2);
      ctx.fill();

      // Crescent shadow
      ctx.fillStyle = palette.top;
      ctx.beginPath();
      ctx.arc(celX + 4.5, celY - 2, 9.5, 0, Math.PI * 2);
      ctx.fill();
    } else {
      const sunHalo = ctx.createRadialGradient(celX, celY, 6, celX, celY, 42);
      sunHalo.addColorStop(0, 'rgba(255, 224, 168, 0.55)');
      sunHalo.addColorStop(1, 'rgba(255, 224, 168, 0)');
      ctx.fillStyle = sunHalo;
      ctx.beginPath();
      ctx.arc(celX, celY, 42, 0, Math.PI * 2);
      ctx.fill();

      ctx.fillStyle = '#ffe5b4';
      ctx.beginPath();
      ctx.arc(celX, celY, 13, 0, Math.PI * 2);
      ctx.fill();
    }

    // Soft clouds
    if (palette.cloudAlpha > 0.05) {
      const drift = (time * 3.5) % (win.w + 120);
      ctx.fillStyle = 'rgba(220, 228, 240, ' + (palette.cloudAlpha * 0.28).toFixed(3) + ')';
      for (let c = 0; c < 3; c++) {
        const cx = win.x + ((drift + c * (win.w * 0.42)) % (win.w + 100)) - 50;
        const cy = win.y + win.h * (0.24 + c * 0.14);
        ctx.beginPath();
        ctx.ellipse(cx, cy, 42 + c * 10, 12 + c * 3, 0, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // Shooting stars
    if (particles && particles.shootingStars) {
      for (let i = 0; i < particles.shootingStars.length; i++) {
        const st = particles.shootingStars[i];
        const alpha = Math.max(0, 1 - st.life / st.maxLife);
        ctx.strokeStyle = 'rgba(255, 248, 222, ' + alpha.toFixed(3) + ')';
        ctx.lineWidth = 1.8;
        ctx.beginPath();
        ctx.moveTo(st.x, st.y);
        ctx.lineTo(st.x - st.vx * 0.12, st.y - st.vy * 0.12);
        ctx.stroke();
      }
    }

    // Distant neighborhood rooftops silhouette
    const horizonY = win.y + win.h;
    ctx.fillStyle = '#121521';
    const buildings = [
      { rx: 0.0, rw: 0.16, rh: 0.24 },
      { rx: 0.14, rw: 0.14, rh: 0.32 },
      { rx: 0.27, rw: 0.18, rh: 0.20 },
      { rx: 0.44, rw: 0.15, rh: 0.35 },
      { rx: 0.58, rw: 0.20, rh: 0.22 },
      { rx: 0.77, rw: 0.25, rh: 0.29 }
    ];
    for (let i = 0; i < buildings.length; i++) {
      const b = buildings[i];
      const bx = win.x + b.rx * win.w;
      const bw = b.rw * win.w + 2;
      const bh = b.rh * win.h;
      ctx.fillRect(bx, horizonY - bh, bw, bh);

      // Tiny warm apartment windows at dusk/night
      if (palette.starAlpha > 0.22) {
        ctx.fillStyle = 'rgba(248, 206, 132, ' + (0.28 + palette.starAlpha * 0.45).toFixed(2) + ')';
        const rows = Math.max(1, Math.floor(bh / 18));
        for (let r = 0; r < rows; r++) {
          if ((i + r) % 2 === 0) {
            ctx.fillRect(bx + 6, horizonY - bh + 7 + r * 14, 4, 5);
          }
          if (bw > 26 && (i + r) % 3 === 1) {
            ctx.fillRect(bx + 16, horizonY - bh + 7 + r * 14, 4, 5);
          }
        }
        ctx.fillStyle = '#121521';
      }
    }

    // Rain streaks
    if (particles && particles.rain && particles.rain.length > 0) {
      ctx.lineWidth = 1.1;
      for (let i = 0; i < particles.rain.length; i++) {
        const d = particles.rain[i];
        ctx.strokeStyle = 'rgba(198, 218, 238, ' + d.alpha.toFixed(2) + ')';
        ctx.beginPath();
        ctx.moveTo(d.x, d.y);
        ctx.lineTo(d.x - d.len * 0.14, d.y + d.len);
        ctx.stroke();
      }
    }

    // Sliding glass droplets
    if (particles && particles.glassDrops && particles.glassDrops.length > 0) {
      for (let i = 0; i < particles.glassDrops.length; i++) {
        const g = particles.glassDrops[i];
        ctx.fillStyle = 'rgba(218, 234, 248, ' + (g.alpha * 0.65).toFixed(2) + ')';
        ctx.beginPath();
        ctx.arc(g.x, g.y, g.r, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    ctx.restore();

    // Window wooden frame & cross mullions
    ctx.save();
    ctx.strokeStyle = '#332721';
    ctx.lineWidth = 7;
    roundRectPath(ctx, win.x, win.y, win.w, win.h, 10);
    ctx.stroke();

    ctx.strokeStyle = '#2a201b';
    ctx.lineWidth = 4;
    ctx.beginPath();
    ctx.moveTo(win.x + win.w / 2, win.y);
    ctx.lineTo(win.x + win.w / 2, win.y + win.h);
    ctx.moveTo(win.x, win.y + win.h * 0.56);
    ctx.lineTo(win.x + win.w, win.y + win.h * 0.56);
    ctx.stroke();

    // Window sill
    ctx.fillStyle = '#3f3028';
    roundRectPath(ctx, win.x - 10, win.y + win.h - 2, win.w + 20, 10, 4);
    ctx.fill();
    ctx.restore();
  }

  function drawDesk(ctx, layout, lampOn) {
    const { w, deskY, deskH, lamp } = layout;

    // Desk top surface
    const deskGrad = ctx.createLinearGradient(0, deskY, 0, deskY + deskH);
    deskGrad.addColorStop(0, lampOn ? '#563c2c' : '#3a2b24');
    deskGrad.addColorStop(1, lampOn ? '#37251b' : '#241a16');
    ctx.fillStyle = deskGrad;
    ctx.fillRect(0, deskY, w, deskH);

    // Subtle top edge highlight
    ctx.fillStyle = lampOn ? 'rgba(255, 206, 140, 0.16)' : 'rgba(170, 190, 220, 0.08)';
    ctx.fillRect(0, deskY, w, 2);

    // Warm light pool on desk from lamp
    if (lampOn) {
      const pool = ctx.createRadialGradient(
        lamp.x + 28,
        deskY + 12,
        8,
        lamp.x + 36,
        deskY + 16,
        Math.max(130, w * 0.34)
      );
      pool.addColorStop(0, 'rgba(255, 198, 118, 0.28)');
      pool.addColorStop(0.55, 'rgba(255, 178, 92, 0.10)');
      pool.addColorStop(1, 'rgba(255, 178, 92, 0)');
      ctx.fillStyle = pool;
      ctx.fillRect(0, deskY, w, deskH);
    }
  }

  function drawLamp(ctx, lamp, lampOn) {
    const x = lamp.x;
    const y = lamp.y;

    ctx.save();
    // Soft volumetric light cone behind shade
    if (lampOn) {
      const cone = ctx.createRadialGradient(x + 20, y - 64, 6, x + 26, y - 40, 115);
      cone.addColorStop(0, 'rgba(255, 214, 140, 0.42)');
      cone.addColorStop(0.45, 'rgba(255, 184, 96, 0.14)');
      cone.addColorStop(1, 'rgba(255, 184, 96, 0)');
      ctx.fillStyle = cone;
      ctx.beginPath();
      ctx.arc(x + 22, y - 54, 115, 0, Math.PI * 2);
      ctx.fill();
    }

    // Lamp base
    ctx.fillStyle = '#2d2625';
    ctx.beginPath();
    ctx.ellipse(x, y + 2, 20, 6, 0, 0, Math.PI * 2);
    ctx.fill();

    // Articulated arm
    ctx.strokeStyle = '#6e5c4f';
    ctx.lineWidth = 4;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    ctx.beginPath();
    ctx.moveTo(x, y);
    ctx.lineTo(x - 10, y - 48);
    ctx.lineTo(x + 14, y - 82);
    ctx.stroke();

    // Joint dot
    ctx.fillStyle = '#c9a06a';
    ctx.beginPath();
    ctx.arc(x - 10, y - 48, 3.5, 0, Math.PI * 2);
    ctx.fill();

    // Lamp shade
    ctx.fillStyle = lampOn ? '#d98a4e' : '#584b44';
    ctx.beginPath();
    ctx.moveTo(x + 4, y - 88);
    ctx.lineTo(x + 28, y - 80);
    ctx.lineTo(x + 36, y - 60);
    ctx.lineTo(x - 4, y - 68);
    ctx.closePath();
    ctx.fill();

    // Bulb glow
    if (lampOn) {
      ctx.fillStyle = '#fff0c4';
      ctx.beginPath();
      ctx.ellipse(x + 16, y - 64, 9, 4, 0.25, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.restore();
  }

  function drawPlant(ctx, plant, stageIndex, time, reducedMotion) {
    const x = plant.x;
    const y = plant.y;
    const sway = reducedMotion ? 0 : Math.sin(time * 1.4) * 2.2;

    ctx.save();
    // Shadow
    ctx.fillStyle = 'rgba(0, 0, 0, 0.25)';
    ctx.beginPath();
    ctx.ellipse(x, y + 6, 19, 5, 0, 0, Math.PI * 2);
    ctx.fill();

    // Terracotta pot
    ctx.fillStyle = '#b46246';
    ctx.beginPath();
    ctx.moveTo(x - 16, y - 16);
    ctx.lineTo(x + 16, y - 16);
    ctx.lineTo(x + 12, y + 5);
    ctx.lineTo(x - 12, y + 5);
    ctx.closePath();
    ctx.fill();

    // Pot rim
    ctx.fillStyle = '#c87355';
    roundRectPath(ctx, x - 19, y - 22, 38, 7, 3);
    ctx.fill();

    // Soil
    ctx.fillStyle = '#3b281e';
    ctx.beginPath();
    ctx.ellipse(x, y - 21, 14, 3.2, 0, 0, Math.PI * 2);
    ctx.fill();

    // Growth stages 0..4
    if (stageIndex <= 0) {
      // Semilla
      ctx.fillStyle = '#8b9e5b';
      ctx.beginPath();
      ctx.ellipse(x, y - 23, 3.2, 2.2, 0.2, 0, Math.PI * 2);
      ctx.fill();
    } else if (stageIndex === 1) {
      // Brote
      ctx.strokeStyle = '#6da66b';
      ctx.lineWidth = 2.5;
      ctx.beginPath();
      ctx.moveTo(x, y - 22);
      ctx.quadraticCurveTo(x + sway * 0.5, y - 32, x + sway, y - 38);
      ctx.stroke();

      ctx.fillStyle = '#82be7a';
      ctx.beginPath();
      ctx.ellipse(x - 5 + sway, y - 38, 6, 3.5, -0.45, 0, Math.PI * 2);
      ctx.ellipse(x + 5 + sway, y - 38, 6, 3.5, 0.45, 0, Math.PI * 2);
      ctx.fill();
    } else {
      // Taller stem for stages 2, 3, 4
      const topY = stageIndex >= 3 ? y - 58 : y - 50;
      ctx.strokeStyle = '#5a945b';
      ctx.lineWidth = 3;
      ctx.beginPath();
      ctx.moveTo(x, y - 22);
      ctx.quadraticCurveTo(x + sway * 0.5, (y - 22 + topY) / 2, x + sway, topY);
      ctx.stroke();

      // Leaves
      ctx.fillStyle = '#6fb06c';
      ctx.beginPath();
      ctx.ellipse(x - 10 + sway * 0.6, y - 35, 10, 4.8, -0.5, 0, Math.PI * 2);
      ctx.ellipse(x + 10 + sway * 0.6, y - 39, 10, 4.8, 0.45, 0, Math.PI * 2);
      ctx.fill();

      ctx.fillStyle = '#85c47f';
      ctx.beginPath();
      ctx.ellipse(x - 8 + sway * 0.9, y - 48, 8.5, 4.2, -0.35, 0, Math.PI * 2);
      ctx.fill();

      if (stageIndex === 3) {
        // Pimpollo
        ctx.fillStyle = '#e89d84';
        ctx.beginPath();
        ctx.ellipse(x + sway, topY - 4, 4.5, 6.5, 0, 0, Math.PI * 2);
        ctx.fill();
      } else if (stageIndex >= 4) {
        // En flor
        const fx = x + sway;
        const fy = topY - 4;
        ctx.fillStyle = '#f2b591';
        for (let p = 0; p < 5; p++) {
          const angle = (p * Math.PI * 2) / 5 + time * 0.15;
          ctx.beginPath();
          ctx.arc(fx + Math.cos(angle) * 6, fy + Math.sin(angle) * 6, 4.8, 0, Math.PI * 2);
          ctx.fill();
        }
        ctx.fillStyle = '#ffe082';
        ctx.beginPath();
        ctx.arc(fx, fy, 4.2, 0, Math.PI * 2);
        ctx.fill();
      }
    }
    ctx.restore();
  }

  function drawMate(ctx, mate, particles) {
    const x = mate.x;
    const y = mate.y;

    ctx.save();
    // Shadow
    ctx.fillStyle = 'rgba(0, 0, 0, 0.28)';
    ctx.beginPath();
    ctx.ellipse(x, y + 6, 15, 4.5, 0, 0, Math.PI * 2);
    ctx.fill();

    // Steam puffs
    if (particles && particles.steam) {
      for (let i = 0; i < particles.steam.length; i++) {
        const s = particles.steam[i];
        const alpha = Math.max(0, (1 - s.life / s.maxLife) * 0.34);
        ctx.fillStyle = 'rgba(240, 236, 228, ' + alpha.toFixed(3) + ')';
        ctx.beginPath();
        ctx.arc(s.x, s.y, s.r, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // Bombilla
    ctx.strokeStyle = '#c8cfd6';
    ctx.lineWidth = 2.6;
    ctx.lineCap = 'round';
    ctx.beginPath();
    ctx.moveTo(x + 2, y - 20);
    ctx.lineTo(x + 15, y - 41);
    ctx.stroke();

    // Mate gourd body
    ctx.fillStyle = '#7c4d32';
    ctx.beginPath();
    ctx.ellipse(x, y - 8, 14, 15, 0, 0, Math.PI * 2);
    ctx.fill();

    // Highlight on gourd
    ctx.fillStyle = 'rgba(255, 220, 185, 0.18)';
    ctx.beginPath();
    ctx.ellipse(x - 5, y - 10, 4, 8, -0.2, 0, Math.PI * 2);
    ctx.fill();

    // Metal virola rim
    ctx.fillStyle = '#b9c0c8';
    roundRectPath(ctx, x - 11, y - 24, 22, 5, 2.5);
    ctx.fill();

    // Yerba green peek
    ctx.fillStyle = '#5c7c47';
    ctx.beginPath();
    ctx.ellipse(x, y - 23.5, 8.5, 2.2, 0, 0, Math.PI * 2);
    ctx.fill();

    ctx.restore();
  }

  function drawCat(ctx, cat, catAwakeTimer, particles, time, reducedMotion) {
    const x = cat.x;
    const y = cat.y;
    const awake = catAwakeTimer > 0;
    const breath = reducedMotion ? 0 : Math.sin(time * 2.1) * 1.4;

    ctx.save();
    // Shadow
    ctx.fillStyle = 'rgba(0, 0, 0, 0.28)';
    ctx.beginPath();
    ctx.ellipse(x, y + 6, 32, 7, 0, 0, Math.PI * 2);
    ctx.fill();

    // Curled body
    ctx.fillStyle = '#d48d57';
    ctx.beginPath();
    ctx.ellipse(x - 2, y - 5 - breath * 0.4, 27, 15 + breath * 0.5, 0, 0, Math.PI * 2);
    ctx.fill();

    // Soft cream belly/stripe accent
    ctx.fillStyle = '#e7b182';
    ctx.beginPath();
    ctx.ellipse(x - 8, y - 2, 12, 7, 0.15, 0, Math.PI * 2);
    ctx.fill();

    // Tail curled around front
    ctx.strokeStyle = '#c47a45';
    ctx.lineWidth = 6.5;
    ctx.lineCap = 'round';
    ctx.beginPath();
    ctx.moveTo(x - 24, y - 2);
    ctx.quadraticCurveTo(x - 10, y + 9, x + 16, y + 4);
    ctx.stroke();

    // Head
    const headX = x + 15;
    const headY = awake ? y - 18 : y - 12;
    ctx.fillStyle = '#d48d57';
    ctx.beginPath();
    ctx.arc(headX, headY, 12.5, 0, Math.PI * 2);
    ctx.fill();

    // Ears
    ctx.beginPath();
    ctx.moveTo(headX - 10, headY - 6);
    ctx.lineTo(headX - 12, headY - 19);
    ctx.lineTo(headX - 2, headY - 11);
    ctx.closePath();
    ctx.fill();

    ctx.beginPath();
    ctx.moveTo(headX + 2, headY - 11);
    ctx.lineTo(headX + 11, headY - 19);
    ctx.lineTo(headX + 11, headY - 6);
    ctx.closePath();
    ctx.fill();

    // Inner ears
    ctx.fillStyle = '#eab39a';
    ctx.beginPath();
    ctx.moveTo(headX - 9, headY - 8);
    ctx.lineTo(headX - 10, headY - 15);
    ctx.lineTo(headX - 4, headY - 10);
    ctx.closePath();
    ctx.fill();

    // Eyes (happy curved arcs when awake, sleeping arcs when resting)
    ctx.strokeStyle = '#2d1f18';
    ctx.lineWidth = 1.6;
    ctx.beginPath();
    if (awake) {
      ctx.arc(headX - 4.5, headY - 1, 2.6, Math.PI, 0);
      ctx.stroke();
      ctx.beginPath();
      ctx.arc(headX + 4.5, headY - 1, 2.6, Math.PI, 0);
      ctx.stroke();
    } else {
      ctx.arc(headX - 4.5, headY, 2.5, 0, Math.PI);
      ctx.stroke();
      ctx.beginPath();
      ctx.arc(headX + 4.5, headY, 2.5, 0, Math.PI);
      ctx.stroke();
    }

    // Little pink nose
    ctx.fillStyle = '#e58e88';
    ctx.beginPath();
    ctx.arc(headX, headY + 2.5, 1.8, 0, Math.PI * 2);
    ctx.fill();

    // Floating zZz when sleeping
    if (!awake) {
      const zFloat = reducedMotion ? 0 : (time * 9) % 16;
      const zAlpha = 0.25 + 0.45 * Math.sin(((time * 1.4) % Math.PI));
      ctx.fillStyle = 'rgba(232, 224, 210, ' + zAlpha.toFixed(2) + ')';
      ctx.font = '600 11px system-ui, sans-serif';
      ctx.fillText('z', headX + 14, headY - 10 - zFloat * 0.5);
      ctx.font = '600 9px system-ui, sans-serif';
      ctx.fillText('z', headX + 22, headY - 18 - zFloat * 0.7);
    }

    // Floating hearts when petted
    if (particles && particles.hearts) {
      for (let i = 0; i < particles.hearts.length; i++) {
        const ht = particles.hearts[i];
        const alpha = Math.max(0, 1 - ht.life / ht.maxLife);
        ctx.fillStyle = 'rgba(244, 143, 143, ' + alpha.toFixed(2) + ')';
        ctx.font = '13px system-ui, sans-serif';
        ctx.fillText('♥', ht.x, ht.y);
      }
    }

    ctx.restore();
  }

  function drawMateToast(ctx, layout, toast) {
    if (!toast || !toast.text || toast.alpha <= 0.02) return;
    ctx.save();
    ctx.globalAlpha = Math.min(1, toast.alpha);
    ctx.font = '500 12px system-ui, -apple-system, sans-serif';
    const textW = ctx.measureText(toast.text).width;
    const padX = 12;
    const boxW = Math.min(layout.w - 24, textW + padX * 2);
    const boxH = 28;
    const bx = Math.max(12, Math.min(layout.w - boxW - 12, layout.mate.x - boxW / 2));
    const by = Math.max(12, layout.mate.y - 84);

    ctx.fillStyle = 'rgba(24, 21, 28, 0.88)';
    roundRectPath(ctx, bx, by, boxW, boxH, 14);
    ctx.fill();

    ctx.strokeStyle = 'rgba(240, 195, 135, 0.35)';
    ctx.lineWidth = 1;
    ctx.stroke();

    ctx.fillStyle = '#f5eadb';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(toast.text, bx + boxW / 2, by + boxH / 2 + 0.5, boxW - 16);
    ctx.restore();
  }

  function renderScene(ctx, layout, state) {
    const { w, h } = layout;
    const hour = state.hour !== undefined ? state.hour : new Date().getHours() + new Date().getMinutes() / 60;
    const palette = Sky.getSkyPalette(hour, state.skyMood);

    // Wall backdrop
    const wallGrad = ctx.createLinearGradient(0, 0, 0, layout.deskY);
    if (state.lampOn) {
      wallGrad.addColorStop(0, '#1e1922');
      wallGrad.addColorStop(1, '#2b2226');
    } else {
      wallGrad.addColorStop(0, '#131520');
      wallGrad.addColorStop(1, '#1a1d2b');
    }
    ctx.fillStyle = wallGrad;
    ctx.fillRect(0, 0, w, layout.deskY);

    // Window & sky
    drawSky(ctx, layout.win, palette, state.particles, state.time || 0);

    // Desk
    drawDesk(ctx, layout, state.lampOn);

    // Desk props
    drawLamp(ctx, layout.lamp, state.lampOn);
    drawPlant(ctx, layout.plant, state.plantStageIndex || 0, state.time || 0, Boolean(state.reducedMotion));
    drawMate(ctx, layout.mate, state.particles);
    drawCat(ctx, layout.cat, state.catAwakeTimer || 0, state.particles, state.time || 0, Boolean(state.reducedMotion));

    // Floating micro-note if active
    drawMateToast(ctx, layout, state.mateToast);

    return palette;
  }

  return {
    computeLayout,
    hitTest,
    renderScene
  };
});
