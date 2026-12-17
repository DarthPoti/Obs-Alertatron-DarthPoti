/* Alertatron · Alertas prefabricadas V1.0 — by DarthPoti
 * Paneles gama Tron (6) y personajes originales (4) dibujados en canvas 2D.
 * Cada función dibuja un fotograma a partir del tiempo t (ms). Sin dependencias.
 * Licencia de los assets: ver LICENCIA-ASSETS.md (by DarthPoti).
 */
(function (G) {
  'use strict';
  const C = {
    fondo: 'rgba(17,22,29,0.90)', fondoS: '#11161d', borde: '#4f80d1', acento: '#c43b3b',
    titulo: '#50a0e0', nombre: '#ffffff', mensaje: '#c8c8c8', scan: 'rgba(79,128,209,0.05)',
    azul: '#4a9be0', azulC: '#8cbfff', rojo: '#c43b3b', rojoC: '#e06a6a',
  };
  const F = '"DejaVu Sans", "Segoe UI", Arial, sans-serif';
  const FM = '"DejaVu Sans Mono", Consolas, monospace';
  const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
  const seg = (t, a, b) => clamp((t - a) / (b - a));
  const eo = x => 1 - Math.pow(1 - x, 3);
  const ei = x => x * x * x;
  const eio = x => (x < 0.5 ? 4 * x * x * x : 1 - Math.pow(-2 * x + 2, 3) / 2);
  const eback = x => { const c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * Math.pow(x - 1, 3) + c1 * Math.pow(x - 1, 2); };
  const eelastic = x => (x === 0 || x === 1) ? x : Math.pow(2, -10 * x) * Math.sin((x * 10 - 0.75) * (2 * Math.PI / 3)) + 1;
  const rnd = i => { const x = Math.sin(i * 127.1 + 311.7) * 43758.5453; return x - Math.floor(x); };
  const lerp = (a, b, k) => a + (b - a) * k;
  const DEF = { titulo: 'NUEVO SEGUIDOR', nombre: 'DarthPoti', mensaje: '¡Gracias por unirte al escuadrón!' };

  /* ---------- utilidades de panel ---------- */
  const PW = 900, PH = 260, X = 40, Y = 35, W = 820, H = 190, DUR = 6000;

  function scanlines(ctx, x, y, w, h, off = 0) {
    ctx.fillStyle = C.scan;
    for (let yy = y + (off % 4); yy < y + h; yy += 4) ctx.fillRect(x, yy, w, 1);
  }
  function brackets(ctx, x, y, w, h, gap = 8, len = 26, th = 3, col = C.borde) {
    ctx.fillStyle = col;
    const L = x - gap, R = x + w + gap, T = y - gap, B = y + h + gap;
    ctx.fillRect(L, T, len, th); ctx.fillRect(L, T, th, len);
    ctx.fillRect(R - len, T, len, th); ctx.fillRect(R - th, T, th, len);
    ctx.fillRect(L, B - th, len, th); ctx.fillRect(L, B - len, th, len);
    ctx.fillRect(R - len, B - th, len, th); ctx.fillRect(R - th, B - len, th, len);
  }
  function baseFrame(ctx, x, y, w, h, opt = {}) {
    ctx.fillStyle = C.fondo; ctx.fillRect(x, y, w, h);
    scanlines(ctx, x, y, w, h, opt.scanOff || 0);
    ctx.fillStyle = C.borde; ctx.fillRect(x, y, w, 2); ctx.fillRect(x, y + h - 2, w, 2);
    if (opt.side !== false) { ctx.fillStyle = C.acento; ctx.fillRect(x, y, 8, h); }
  }
  function txt(ctx, s, x, y, size, col, bold = true, font = F, align = 'left') {
    ctx.font = `${bold ? 'bold ' : ''}${size}px ${font}`;
    ctx.fillStyle = col; ctx.textBaseline = 'top'; ctx.textAlign = align;
    ctx.fillText(s, x, y);
  }
  function scramble(s, k, t, seed = 0) {
    const chars = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789#$%&@';
    const n = Math.floor(s.length * k);
    let out = s.slice(0, n);
    for (let i = n; i < s.length; i++) {
      if (s[i] === ' ') { out += ' '; continue; }
      out += chars[Math.floor(rnd(i * 7 + Math.floor(t / 45) * 13 + seed) * chars.length)];
    }
    return out;
  }
  const typed = (s, t, start, per) => s.slice(0, clamp(Math.floor((t - start) / per), 0, s.length));
  function glow(ctx, col, blur) { ctx.shadowColor = col; ctx.shadowBlur = blur; }
  function noGlow(ctx) { ctx.shadowBlur = 0; ctx.shadowColor = 'transparent'; }
  function textBlock(ctx, o, t, a, dx = 0, mode = {}) {
    ctx.save(); ctx.globalAlpha *= a;
    const tt = mode.titulo != null ? mode.titulo : '> ' + o.titulo;
    txt(ctx, tt, X + 40 + dx, Y + 24, 30, mode.tcol || C.titulo);
    txt(ctx, mode.nombre != null ? mode.nombre : o.nombre, X + 40 + dx + (mode.ndx || 0), Y + 64, 64, C.nombre);
    ctx.globalAlpha *= (mode.ma != null ? mode.ma : 1);
    txt(ctx, o.mensaje, X + 40 + dx, Y + 142, 28, C.mensaje, false);
    ctx.restore();
  }

  /* 1 · TRON ESCÁNER (tiempos de la fase 0) */
  function pEscaner(ctx, t, o) {
    const close = seg(t, DUR - 400, DUR);
    const w = W * eo(seg(t, 0, 350));
    const h = lerp(H, 2, eio(close));
    const x = X + (W - w) / 2, y = Y + (H - h) / 2;
    if (w < 1) return;
    ctx.save();
    brackets(ctx, x, y, w, h);
    baseFrame(ctx, x, y, w, h, { scanOff: t / 40 });
    ctx.beginPath(); ctx.rect(x, y, w, h); ctx.clip();
    // barra de escáner
    const sp = seg(t, 350, 1150);
    if (sp > 0 && sp < 1) {
      const bx = X + (W + 70) * sp - 70;
      ctx.fillStyle = 'rgba(102,158,242,0.22)'; ctx.fillRect(bx, y, 70, h);
      ctx.fillStyle = 'rgba(140,191,255,0.65)'; ctx.fillRect(bx + 66, y, 4, h);
    }
    if (close === 0) {
      const title = '> ' + typed(o.titulo, t, 300, 25);
      const cur = Math.floor(t / 150) % 2 ? '_' : '';
      const gx = (t > 350 && t < 750) ? Math.round((rnd(Math.floor(t / 33)) * 2 - 1) * 11) : 0;
      txt(ctx, title + cur, X + 40, Y + 24, 30, C.titulo);
      if (t > 350) txt(ctx, o.nombre, X + 40 + gx, Y + 64, 64, C.nombre);
      ctx.globalAlpha = seg(t, 900, 1300);
      txt(ctx, o.mensaje, X + 40, Y + 142, 28, C.mensaje, false);
      ctx.globalAlpha = 1;
    }
    if (close > 0) { ctx.fillStyle = C.acento; ctx.fillRect(x, Y + H / 2 - 1, w, 2); }
    ctx.restore();
  }

  /* 2 · RADAR: barrido circular que despliega el panel */
  function pRadar(ctx, t, o) {
    const cx = X + 95, cy = Y + H / 2, R = 78;
    const rin = eback(seg(t, 0, 450));
    const open = eo(seg(t, 350, 850));
    const close = seg(t, DUR - 600, DUR - 200);
    const fin = seg(t, DUR - 250, DUR);
    const w = (W - 95) * open * (1 - eio(close));
    ctx.save();
    // panel que sale del radar
    if (w > 2) {
      const x = cx, y = Y;
      ctx.save(); ctx.beginPath(); ctx.rect(x, y - 12, w + 12, H + 24); ctx.clip();
      brackets(ctx, X, Y, W, H);
      ctx.fillStyle = C.fondo; ctx.fillRect(X, Y, W, H); scanlines(ctx, X, Y, W, H, t / 40);
      ctx.fillStyle = C.borde; ctx.fillRect(X, Y, W, 2); ctx.fillRect(X, Y + H - 2, W, 2);
      const a = seg(t, 650, 900) * (1 - seg(t, DUR - 700, DUR - 550));
      ctx.globalAlpha = a;
      const k = seg(t, 700, 1400);
      txt(ctx, o.titulo, X + 200, Y + 24, 30, C.titulo);
      txt(ctx, scramble(o.nombre, k, t, 3), X + 200, Y + 60, 64, C.nombre);
      ctx.globalAlpha = a * seg(t, 1300, 1700);
      txt(ctx, o.mensaje, X + 200, Y + 142, 28, C.mensaje, false);
      // coordenadas
      ctx.globalAlpha = a * 0.7;
      const az = ((t / 10) % 360).toFixed(0).padStart(3, '0');
      txt(ctx, `CONTACTO · AZ ${az}°`, X + W - 24, Y + 20, 16, C.borde, true, FM, 'right');
      ctx.restore();
    }
    // radar
    const rs = R * rin * (1 - fin);
    if (rs > 0.5) {
      ctx.save(); ctx.translate(cx, cy);
      ctx.fillStyle = 'rgba(17,22,29,0.95)'; ctx.beginPath(); ctx.arc(0, 0, rs, 0, 7); ctx.fill();
      ctx.strokeStyle = C.borde; ctx.lineWidth = 3; ctx.stroke();
      ctx.lineWidth = 1; ctx.strokeStyle = 'rgba(79,128,209,0.45)';
      for (const f of [0.33, 0.66]) { ctx.beginPath(); ctx.arc(0, 0, rs * f, 0, 7); ctx.stroke(); }
      ctx.beginPath(); ctx.moveTo(-rs, 0); ctx.lineTo(rs, 0); ctx.moveTo(0, -rs); ctx.lineTo(0, rs); ctx.stroke();
      const ang = (t / 1400) * Math.PI * 2;
      ctx.save(); ctx.beginPath(); ctx.arc(0, 0, rs, 0, 7); ctx.clip();
      for (let i = 0; i < 24; i++) {
        ctx.fillStyle = `rgba(74,155,224,${0.30 * (1 - i / 24)})`;
        ctx.beginPath(); ctx.moveTo(0, 0); ctx.arc(0, 0, rs, ang - (i + 1) * 0.045, ang - i * 0.045); ctx.fill();
      }
      ctx.strokeStyle = C.azulC; ctx.lineWidth = 2; ctx.beginPath(); ctx.moveTo(0, 0);
      ctx.lineTo(Math.cos(ang) * rs, Math.sin(ang) * rs); ctx.stroke();
      // eco rojo
      const ba = 0.9, bd = ((ang - ba) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2);
      const pulse = clamp(1 - bd / 3);
      ctx.fillStyle = `rgba(196,59,59,${0.35 + 0.65 * pulse})`; glow(ctx, C.acento, 12 * pulse);
      ctx.beginPath(); ctx.arc(Math.cos(ba) * rs * 0.55, Math.sin(ba) * rs * 0.55, 6, 0, 7); ctx.fill();
      ctx.restore(); ctx.restore();
    }
    if (fin > 0 && fin < 1) {
      ctx.fillStyle = C.acento; ctx.globalAlpha = 1 - fin;
      ctx.beginPath(); ctx.arc(cx, cy, 4 + 30 * fin, 0, 7); ctx.strokeStyle = C.acento; ctx.lineWidth = 2; ctx.stroke();
    }
    ctx.restore();
  }

  /* 3 · EXPEDIENTE: ficha que cae, sello y tachón que se retira */
  function pExpediente(ctx, t, o) {
    const drop = seg(t, 0, 520);
    const out = seg(t, DUR - 500, DUR);
    const dy = lerp(-260, 0, eback(drop)) + lerp(0, -40, ei(out));
    ctx.save(); ctx.globalAlpha = drop > 0 ? 1 - out : 0;
    ctx.translate(0, dy);
    // pestaña
    ctx.fillStyle = C.borde; ctx.beginPath();
    ctx.moveTo(X + 30, Y); ctx.lineTo(X + 44, Y - 22); ctx.lineTo(X + 300, Y - 22); ctx.lineTo(X + 314, Y); ctx.fill();
    txt(ctx, 'EXPEDIENTE #' + String(1000 + Math.floor(rnd(o.nombre.length) * 8999)), X + 56, Y - 19, 15, C.fondoS, true, FM);
    baseFrame(ctx, X, Y, W, H, { scanOff: 0 });
    ctx.strokeStyle = 'rgba(79,128,209,0.35)'; ctx.setLineDash([6, 6]); ctx.lineWidth = 1;
    ctx.strokeRect(X + 16, Y + 12, W - 32, H - 24); ctx.setLineDash([]);
    txt(ctx, o.titulo, X + 40, Y + 24, 30, C.titulo);
    txt(ctx, o.nombre, X + 40, Y + 64, 64, C.nombre);
    ctx.font = `bold 64px ${F}`; const nw = ctx.measureText(o.nombre).width;
    // tachón que se retira
    const rv = eio(seg(t, 900, 1350));
    if (rv < 1) { ctx.fillStyle = '#05070a'; ctx.fillRect(X + 36 + nw * rv, Y + 62, (nw + 8) * (1 - rv), 74); }
    ctx.globalAlpha *= seg(t, 1300, 1700);
    txt(ctx, o.mensaje, X + 40, Y + 142, 28, C.mensaje, false);
    ctx.restore();
    // sello
    const sp = seg(t, 600, 780);
    if (sp > 0 && out < 1) {
      ctx.save(); ctx.globalAlpha = Math.min(sp * 2, 1) * (1 - out) * 0.92;
      const s = lerp(2.6, 1, eo(sp));
      const shake = (t > 780 && t < 960) ? (rnd(Math.floor(t / 30)) - 0.5) * 8 : 0;
      ctx.translate(X + W - 170 + shake, Y + 92 + dy); ctx.rotate(-0.21); ctx.scale(s, s);
      ctx.strokeStyle = C.acento; ctx.lineWidth = 5; ctx.strokeRect(-125, -38, 250, 76);
      ctx.lineWidth = 2; ctx.strokeRect(-117, -30, 234, 60);
      txt(ctx, 'APROBADO', 0, -20, 36, C.acento, true, F, 'center');
      ctx.restore();
    }
  }

  /* 4 · SEÑAL: entrada con interferencias y apagado de monitor */
  function pSenal(ctx, t, o) {
    const inn = seg(t, 0, 600);
    const out = seg(t, DUR - 450, DUR - 150);
    const dot = seg(t, DUR - 150, DUR);
    const burst = (t > 2600 && t < 2760) || (t > 4100 && t < 4220);
    const gl = (1 - eo(inn)) + (burst ? 0.5 : 0);
    ctx.save();
    if (dot > 0) {
      ctx.fillStyle = '#fff'; glow(ctx, C.azulC, 20); ctx.globalAlpha = 1 - dot;
      const lw = W * 0.5 * (1 - dot);
      ctx.fillRect(X + W / 2 - lw / 2, Y + H / 2 - 1, lw, 2); ctx.restore(); return;
    }
    const sy = lerp(1, 0.012, eio(out)), sx = lerp(1, 1.04, out);
    ctx.translate(X + W / 2, Y + H / 2); ctx.scale(sx, sy); ctx.translate(-X - W / 2, -Y - H / 2);
    if (inn < 1 && Math.floor(t / 50) % 3 === 0 && t < 450) ctx.globalAlpha = 0.35;
    // franjas desplazadas
    const slices = 10;
    for (let i = 0; i < slices; i++) {
      const sh = H / slices, yy = Y + i * sh;
      const off = gl > 0.02 ? (rnd(i * 3 + Math.floor(t / 40)) - 0.5) * 120 * gl : 0;
      ctx.save(); ctx.beginPath(); ctx.rect(X - 80, yy, W + 160, sh + 0.5); ctx.clip(); ctx.translate(off, 0);
      baseFrame(ctx, X, Y, W, H, { scanOff: t / 30 });
      // separación RGB del nombre
      const rgb = 6 * gl + 1.5;
      ctx.globalCompositeOperation = 'lighter';
      txt(ctx, o.nombre, X + 40 - rgb, Y + 64, 64, 'rgba(196,59,59,0.8)');
      txt(ctx, o.nombre, X + 40 + rgb, Y + 64, 64, 'rgba(79,128,209,0.8)');
      ctx.globalCompositeOperation = 'source-over';
      txt(ctx, o.nombre, X + 40, Y + 64, 64, C.nombre);
      txt(ctx, '▲ ' + o.titulo, X + 40, Y + 24, 30, C.titulo);
      txt(ctx, o.mensaje, X + 40, Y + 142, 28, C.mensaje, false);
      ctx.restore();
    }
    // barras de señal
    const lv = Math.floor(5 * seg(t, 300, 1100));
    for (let i = 0; i < 5; i++) {
      ctx.fillStyle = i < lv ? (i < 4 ? C.azul : C.acento) : 'rgba(79,128,209,0.2)';
      const bh = 12 + i * 9; ctx.fillRect(X + W - 110 + i * 16, Y + 64 - bh + 40, 10, bh);
    }
    txt(ctx, 'SEÑAL', X + W - 110, Y + 112, 14, C.borde, true, FM);
    // ruido
    if (gl > 0.05) {
      for (let i = 0; i < 70 * gl; i++) {
        ctx.fillStyle = `rgba(255,255,255,${0.25 * rnd(i + t)})`;
        ctx.fillRect(X + rnd(i * 5 + Math.floor(t / 30)) * W, Y + rnd(i * 9 + Math.floor(t / 30)) * H, 2 + rnd(i) * 20, 2);
      }
    }
    ctx.restore();
  }

  /* 5 · HEXÁGONOS: panel que se arma con celdas */
  function hexPath(ctx, cx, cy, r) {
    ctx.beginPath();
    for (let i = 0; i < 6; i++) { const a = Math.PI / 6 + i * Math.PI / 3; ctx.lineTo(cx + r * Math.cos(a), cy + r * Math.sin(a)); }
    ctx.closePath();
  }
  function pHex(ctx, t, o) {
    const r = 22, hw = Math.sqrt(3) * r, vh = 1.5 * r;
    const ocx = X + 110, ocy = Y + H / 2;
    const out = seg(t, DUR - 700, DUR);
    ctx.save();
    ctx.beginPath(); ctx.rect(X - 4, Y - 4, W + 8, H + 8); ctx.clip();
    for (let row = -1; row * vh < H + r; row++) {
      for (let col = -1; col * hw < W + hw; col++) {
        const cx = X + col * hw + (row % 2 ? hw / 2 : 0), cy = Y + row * vh;
        const d = Math.hypot(cx - ocx, cy - ocy) / W;
        const k = eback(seg(t, 80 + d * 650, 380 + d * 650));
        const ko = 1 - eo(seg(t, DUR - 700 + d * 450, DUR - 450 + d * 450));
        const s = Math.min(k, ko);
        if (s <= 0.01) continue;
        hexPath(ctx, cx, cy, (r - 1.5) * s);
        const wave = Math.max(0, 1 - Math.abs(((t - 1500) % 1800) / 1800 * 1.6 - d * 1.2 - 0.1) * 8);
        ctx.fillStyle = `rgba(${lerp(17, 60, wave)},${lerp(22, 110, wave)},${lerp(29, 190, wave)},0.92)`;
        ctx.fill();
        const red = rnd(row * 31 + col * 7) > 0.93;
        ctx.strokeStyle = red ? 'rgba(196,59,59,0.8)' : 'rgba(79,128,209,0.35)'; ctx.lineWidth = 1.2; ctx.stroke();
      }
    }
    ctx.restore();
    const fa = seg(t, 500, 800) * (1 - seg(t, DUR - 800, DUR - 550));
    if (fa > 0) {
      ctx.save(); ctx.globalAlpha = fa;
      ctx.fillStyle = C.borde; ctx.fillRect(X, Y, W, 2); ctx.fillRect(X, Y + H - 2, W, 2);
      brackets(ctx, X, Y, W, H);
      // emblema escudo
      hexPath(ctx, ocx, ocy, 58); ctx.fillStyle = 'rgba(17,22,29,0.95)'; ctx.fill();
      ctx.strokeStyle = C.acento; ctx.lineWidth = 4; glow(ctx, C.acento, 10); ctx.stroke(); noGlow(ctx);
      hexPath(ctx, ocx, ocy, 44); ctx.strokeStyle = C.borde; ctx.lineWidth = 2; ctx.stroke();
      txt(ctx, '★', ocx, ocy - 26, 46, C.nombre, true, F, 'center');
      const up = (1 - eo(seg(t, 600, 1100))) * 24;
      ctx.globalAlpha = fa * seg(t, 600, 1000);
      txt(ctx, o.titulo, X + 200, Y + 24 + up, 30, C.titulo);
      txt(ctx, o.nombre, X + 200, Y + 64 + up, 64, C.nombre);
      ctx.globalAlpha = fa * seg(t, 950, 1300);
      txt(ctx, o.mensaje, X + 200, Y + 142, 28, C.mensaje, false);
      ctx.restore();
    }
  }

  /* 6 · OBJETIVO: mira que fija el nombre */
  function pObjetivo(ctx, t, o) {
    const lock = seg(t, 0, 560);
    const out = seg(t, DUR - 500, DUR);
    ctx.save();
    // panel
    const pa = seg(t, 380, 600) * (1 - seg(t, DUR - 450, DUR - 200));
    if (pa > 0) {
      ctx.globalAlpha = pa;
      baseFrame(ctx, X, Y, W, H, { scanOff: t / 40 });
      const flash = t > 560 && t < 760 ? 1 - seg(t, 560, 760) : 0;
      if (flash) { ctx.fillStyle = `rgba(255,255,255,${0.35 * flash})`; ctx.fillRect(X, Y, W, H); }
      const blink = t < 1700 ? (Math.floor(t / 120) % 2) : 1;
      const tcol = t < 1700 ? (blink ? C.acento : C.titulo) : C.acento;
      txt(ctx, o.titulo, X + 200, Y + 24, 30, C.titulo);
      txt(ctx, 'OBJETIVO ADQUIRIDO', X + W - 24, Y + 20, 16, tcol, true, FM, 'right');
      const sl = (1 - eo(seg(t, 600, 1000))) * 60;
      ctx.globalAlpha = pa * seg(t, 600, 900);
      txt(ctx, o.nombre, X + 200 + sl, Y + 60, 64, C.nombre);
      ctx.globalAlpha = pa * seg(t, 1000, 1400);
      txt(ctx, o.mensaje, X + 200, Y + 142, 28, C.mensaje, false);
      const dist = Math.floor(lerp(999, 128, eo(seg(t, 600, 1500))));
      ctx.globalAlpha = pa * 0.75;
      txt(ctx, `RNG ${dist} M`, X + W - 24, Y + 42, 16, C.borde, true, FM, 'right');
      ctx.globalAlpha = 1;
    }
    // escuadras que convergen
    const g = lerp(160, 8, eo(lock)) + lerp(0, 120, ei(out));
    ctx.globalAlpha = Math.min(1, lock * 2) * (1 - out);
    brackets(ctx, X, Y, W, H, g, 36, 3, lock < 1 ? C.acento : C.borde);
    // mira
    const cx = X + 100, cy = Y + H / 2;
    const s = lerp(3.2, 1, eo(lock)) * lerp(1, 0.2, ei(out));
    const rot = lerp(-1.6, 0, eo(lock)) + (t / 3000);
    ctx.translate(cx, cy); ctx.rotate(rot); ctx.scale(s, s);
    ctx.strokeStyle = lock < 1 ? C.acento : C.azulC; ctx.lineWidth = 3 / s;
    glow(ctx, ctx.strokeStyle, 8);
    ctx.beginPath(); ctx.arc(0, 0, 56, 0.25, Math.PI / 2 - 0.25); ctx.stroke();
    ctx.beginPath(); ctx.arc(0, 0, 56, Math.PI / 2 + 0.25, Math.PI - 0.25); ctx.stroke();
    ctx.beginPath(); ctx.arc(0, 0, 56, Math.PI + 0.25, 1.5 * Math.PI - 0.25); ctx.stroke();
    ctx.beginPath(); ctx.arc(0, 0, 56, 1.5 * Math.PI + 0.25, 2 * Math.PI - 0.25); ctx.stroke();
    ctx.beginPath();
    for (const [a, b] of [[0, -1], [0, 1], [-1, 0], [1, 0]]) { ctx.moveTo(a * 20, b * 20); ctx.lineTo(a * 72, b * 72); }
    ctx.stroke();
    ctx.fillStyle = C.acento; ctx.beginPath(); ctx.arc(0, 0, 5, 0, 7); ctx.fill();
    ctx.restore();
  }

  /* 7 · HEX ORO (CodePoti): el escudo Hex en la paleta Hex Oro, con el icono CP.
   * El icono lo pone quien dibuja en G.ALERTATRON_ICONO (Image ya cargada);
   * sin él se dibuja «CP» con la fuente del sistema. */
  const O = { o1: '#f1d27a', o2: '#d4a937', o3: '#a8811f', fondo: '#0d0b12', titulo: '#e2bd55', nombre: '#fbf3de', mensaje: '#e9dcc0' };
  function pHexOro(ctx, t, o) {
    const r = 22, hw = Math.sqrt(3) * r, vh = 1.5 * r;
    const ocx = X + 110, ocy = Y + H / 2;
    ctx.save();
    ctx.beginPath(); ctx.rect(X - 4, Y - 4, W + 8, H + 8); ctx.clip();
    for (let row = -1; row * vh < H + r; row++) {
      for (let col = -1; col * hw < W + hw; col++) {
        const cx = X + col * hw + (row % 2 ? hw / 2 : 0), cy = Y + row * vh;
        const d = Math.hypot(cx - ocx, cy - ocy) / W;
        const k = eback(seg(t, 80 + d * 650, 380 + d * 650));
        const ko = 1 - eo(seg(t, DUR - 700 + d * 450, DUR - 450 + d * 450));
        const s = Math.min(k, ko);
        if (s <= 0.01) continue;
        hexPath(ctx, cx, cy, (r - 1.5) * s);
        const wave = Math.max(0, 1 - Math.abs(((t - 1500) % 1800) / 1800 * 1.6 - d * 1.2 - 0.1) * 8);
        ctx.fillStyle = `rgba(${lerp(16, 120, wave)},${lerp(13, 92, wave)},${lerp(20, 30, wave)},0.93)`;
        ctx.fill();
        const luz = rnd(row * 31 + col * 7) > 0.93;
        ctx.strokeStyle = luz ? 'rgba(241,210,122,0.85)' : 'rgba(212,169,55,0.30)'; ctx.lineWidth = 1.2; ctx.stroke();
      }
    }
    ctx.restore();
    const fa = seg(t, 500, 800) * (1 - seg(t, DUR - 800, DUR - 550));
    if (fa > 0) {
      ctx.save(); ctx.globalAlpha = fa;
      const g = ctx.createLinearGradient(X, 0, X + W, 0);
      g.addColorStop(0, O.o3); g.addColorStop(0.5, O.o1); g.addColorStop(1, O.o3);
      ctx.fillStyle = g; ctx.fillRect(X, Y, W, 2); ctx.fillRect(X, Y + H - 2, W, 2);
      brackets(ctx, X, Y, W, H, 8, 26, 3, O.o2);
      hexPath(ctx, ocx, ocy, 62); ctx.fillStyle = 'rgba(13,11,18,0.96)'; ctx.fill();
      ctx.strokeStyle = O.o2; ctx.lineWidth = 4; glow(ctx, O.o2, 14); ctx.stroke(); noGlow(ctx);
      const ic = G.ALERTATRON_ICONO;
      const pul = 1 + 0.04 * Math.sin(t / 260);
      if (ic && ic.complete) {
        const sz = 112 * pul;
        ctx.drawImage(ic, ocx - sz / 2, ocy - sz / 2, sz, sz);
      } else {
        hexPath(ctx, ocx, ocy, 46); ctx.strokeStyle = O.o3; ctx.lineWidth = 2; ctx.stroke();
        txt(ctx, 'CP', ocx, ocy - 22, 40, O.o1, true, F, 'center');
      }
      const up = (1 - eo(seg(t, 600, 1100))) * 24;
      ctx.globalAlpha = fa * seg(t, 600, 1000);
      txt(ctx, o.titulo, X + 200, Y + 24 + up, 30, O.titulo);
      txt(ctx, o.nombre, X + 200, Y + 64 + up, 64, O.nombre);
      ctx.globalAlpha = fa * seg(t, 950, 1300);
      txt(ctx, o.mensaje, X + 200, Y + 142, 28, O.mensaje, false);
      ctx.restore();
    }
    // destello que barre el panel al entrar
    const sw = seg(t, 700, 1500);
    if (sw > 0 && sw < 1) {
      ctx.save(); ctx.beginPath(); ctx.rect(X, Y, W, H); ctx.clip();
      const sx = X - 200 + (W + 400) * eio(sw);
      const gr = ctx.createLinearGradient(sx - 120, 0, sx + 120, 0);
      gr.addColorStop(0, 'rgba(241,210,122,0)'); gr.addColorStop(0.5, 'rgba(255,243,196,0.22)'); gr.addColorStop(1, 'rgba(241,210,122,0)');
      ctx.fillStyle = gr; ctx.fillRect(sx - 120, Y, 240, H); ctx.restore();
    }
  }

  const PANELS = {
    escaner: { nombre: 'Tron Escáner', fn: pEscaner, desc: 'Se abre desde el centro, la barra de escáner lo cruza, el título se escribe letra a letra y se cierra en una línea roja.' },
    radar: { nombre: 'Radar', fn: pRadar, desc: 'Un radar gira, detecta un eco y despliega el panel; el nombre se descifra carácter a carácter.' },
    expediente: { nombre: 'Expediente', fn: pExpediente, desc: 'La ficha cae con rebote, un sello APROBADO la golpea y el tachón negro se retira para mostrar el nombre.' },
    senal: { nombre: 'Señal', fn: pSenal, desc: 'Entra con interferencias y separación RGB, se llenan las barras de señal y se apaga como un monitor antiguo.' },
    hex: { nombre: 'Escudo Hex', fn: pHex, desc: 'El panel se arma con celdas hexagonales en onda, con emblema de escudo y un pulso de energía.' },
    objetivo: { nombre: 'Objetivo', fn: pObjetivo, desc: 'Una mira gira y fija el objetivo, las escuadras convergen y el título parpadea OBJETIVO ADQUIRIDO.' },
    'hex-oro': { nombre: 'Hex Oro (CodePoti)', fn: pHexOro, desc: 'El escudo Hex en dorado CodePoti: celdas en onda, icono CP que late y un destello de oro.' },
  };

  /* ======================= PERSONAJES ======================= */
  const CW = 640, CH = 640, GX = 320, GY = 600; // anclaje abajo al centro
  const K = {
    piel: '#e2a77e', pielS: '#c98a63', pelo: '#3b2a20', ropa: '#1f2631', ropaS: '#161b23',
    metal: '#2b333e', metalC: '#3c4654', metalS: '#1a2028', casco: '#3a4048',
  };
  function rr(ctx, x, y, w, h, r) { ctx.beginPath(); ctx.roundRect(x, y, w, h, r); }
  function shadow(ctx, w, a = 0.35) {
    ctx.save(); ctx.fillStyle = `rgba(0,0,0,${a})`; ctx.beginPath(); ctx.ellipse(0, 0, w, w * 0.18, 0, 0, 7); ctx.fill(); ctx.restore();
  }
  function line(ctx, pts, col, w) {
    ctx.strokeStyle = col; ctx.lineWidth = w; ctx.lineCap = 'round'; ctx.lineJoin = 'round';
    ctx.beginPath(); pts.forEach((p, i) => i ? ctx.lineTo(p[0], p[1]) : ctx.moveTo(p[0], p[1])); ctx.stroke();
  }
  // confeti periódico (bucle perfecto): periodo P
  function confetti(ctx, t, P, n, ox, oy, spread = 1) {
    const cols = [C.rojo, C.azul, '#ffffff', C.azulC, C.rojoC];
    for (let i = 0; i < n; i++) {
      const b = rnd(i * 3.1) * P, life = 1100 + rnd(i) * 400;
      const age = ((t - b) % P + P) % P;
      if (age > life) continue;
      const k = age / life;
      const ang = -Math.PI / 2 + (rnd(i * 5.7) - 0.5) * 2.2 * spread;
      const sp = 260 + rnd(i * 2.3) * 220;
      const x = ox + Math.cos(ang) * sp * k;
      const y = oy + Math.sin(ang) * sp * k + 520 * k * k;
      ctx.save(); ctx.globalAlpha = 1 - k * k; ctx.translate(x, y); ctx.rotate(age / 90 + i);
      ctx.fillStyle = cols[i % cols.length];
      ctx.fillRect(-6, -3 * Math.abs(Math.cos(age / 120 + i)) - 1, 12, 6 * Math.abs(Math.cos(age / 120 + i)) + 2);
      ctx.restore();
    }
  }
  function sparks(ctx, t, n, r, col, P = 2000) {
    for (let i = 0; i < n; i++) {
      const a = (t / P) * Math.PI * 2 * (i % 2 ? 1 : -1) + i * (Math.PI * 2 / n);
      const rr2 = r + Math.sin(t / 300 + i) * 10;
      ctx.save(); ctx.fillStyle = col; glow(ctx, col, 12);
      ctx.translate(Math.cos(a) * rr2, Math.sin(a) * rr2 * 0.5);
      star(ctx, 0, 0, 7 + 3 * Math.sin(t / 200 + i)); ctx.fill(); ctx.restore();
    }
  }
  function star(ctx, x, y, r) {
    ctx.beginPath();
    for (let i = 0; i < 8; i++) { const rad = i % 2 ? r * 0.35 : r; const a = i * Math.PI / 4; ctx.lineTo(x + Math.cos(a) * rad, y + Math.sin(a) * rad); }
    ctx.closePath();
  }
  function teleport(ctx, k, h, col = C.azulC) { // línea de escaneo vertical que "absorbe"
    ctx.save(); ctx.globalAlpha = Math.sin(k * Math.PI); glow(ctx, col, 25); ctx.fillStyle = col;
    ctx.fillRect(-120, -h * (1 - k) - 2, 240, 4); ctx.restore();
  }

  /* --- Personaje 1: COMANDANTE POTI (chibi del avatar de DarthPoti) --- */
  function drawPoti(ctx, p) {
    ctx.save();
    // piernas
    const lg = p.legs || 0;
    for (const s of [-1, 1]) {
      ctx.save(); ctx.translate(s * 26, -58); ctx.rotate(s * lg);
      rr(ctx, -15, 0, 30, 52, 10); ctx.fillStyle = K.ropaS; ctx.fill();
      rr(ctx, -19, 44, 40, 16, 8); ctx.fillStyle = '#2d3440'; ctx.fill();
      ctx.restore();
    }
    // brazos traseros/delanteros
    const arm = (s, a) => {
      ctx.save(); ctx.translate(s * 58, -138); ctx.rotate(-s * a);
      line(ctx, [[0, 0], [0, 62]], K.ropa, 26);
      ctx.fillStyle = K.piel; ctx.beginPath(); ctx.arc(0, 70, 14, 0, 7); ctx.fill();
      ctx.restore();
    };
    arm(-1, p.armL || 0.15); arm(1, p.armR || 0.15);
    // cuerpo (sudadera)
    rr(ctx, -66, -158, 132, 108, [34, 34, 18, 18]); ctx.fillStyle = K.ropa; ctx.fill();
    ctx.fillStyle = K.ropaS; ctx.fillRect(-66, -66, 132, 10);
    // cuello en V con franjas
    line(ctx, [[-34, -156], [0, -128], [34, -156]], C.rojo, 7);
    line(ctx, [[-26, -158], [0, -137], [26, -158]], C.azul, 5);
    // parche DP
    rr(ctx, 18, -116, 34, 22, 4); ctx.fillStyle = '#11161d'; ctx.fill(); ctx.strokeStyle = C.rojo; ctx.lineWidth = 2.5; ctx.stroke();
    txt(ctx, 'DP', 35, -113, 14, '#fff', true, F, 'center');
    // cabeza
    ctx.save(); ctx.translate(0, -158); ctx.rotate(p.tilt || 0); ctx.translate(0, 158);
    ctx.fillStyle = K.pielS; ctx.fillRect(-18, -178, 36, 26);
    ctx.beginPath(); ctx.ellipse(0, -250, 86, 92, 0, 0, 7); ctx.fillStyle = K.piel; ctx.fill();
    // pelo
    ctx.fillStyle = K.pelo; ctx.beginPath();
    ctx.moveTo(-86, -250); ctx.bezierCurveTo(-92, -330, -40, -352, 0, -350);
    ctx.lineTo(10, -366); ctx.lineTo(22, -348); ctx.lineTo(38, -360); ctx.lineTo(44, -340);
    ctx.bezierCurveTo(80, -330, 94, -300, 86, -250);
    ctx.bezierCurveTo(78, -282, 50, -300, 20, -296); ctx.bezierCurveTo(-20, -306, -70, -300, -86, -250); ctx.fill();
    // cejas
    const eb = p.brow || 0;
    line(ctx, [[-56, -268 - eb], [-20, -274 - eb]], K.pelo, 9);
    line(ctx, [[20, -274 - eb], [56, -268 - eb]], K.pelo, 9);
    // ojos
    for (const s of [-1, 1]) {
      if (p.blink) { line(ctx, [[s * 38 - 14, -248], [s * 38 + 14, -248]], '#2a1d16', 4); continue; }
      if (p.happy) { line(ctx, [[s * 38 - 13, -244], [s * 38, -256], [s * 38 + 13, -244]], '#2a1d16', 5); continue; }
      ctx.fillStyle = '#fff'; ctx.beginPath(); ctx.ellipse(s * 38, -248, 15, 13, 0, 0, 7); ctx.fill();
      ctx.fillStyle = '#5a3a24'; ctx.beginPath(); ctx.arc(s * 38 + 2, -247, 8, 0, 7); ctx.fill();
      ctx.fillStyle = '#111'; ctx.beginPath(); ctx.arc(s * 38 + 2, -247, 4, 0, 7); ctx.fill();
      ctx.fillStyle = '#fff'; ctx.beginPath(); ctx.arc(s * 38 + 5, -250, 2, 0, 7); ctx.fill();
    }
    // nariz
    line(ctx, [[0, -240], [-5, -220], [3, -218]], K.pielS, 3.5);
    // bigote y perilla
    ctx.fillStyle = K.pelo;
    ctx.beginPath(); ctx.moveTo(-34, -200); ctx.quadraticCurveTo(-16, -216, 0, -206); ctx.quadraticCurveTo(16, -216, 34, -200);
    ctx.quadraticCurveTo(16, -206, 0, -198); ctx.quadraticCurveTo(-16, -206, -34, -200); ctx.fill();
    ctx.beginPath(); ctx.moveTo(-14, -178); ctx.quadraticCurveTo(0, -170, 14, -178); ctx.lineTo(8, -158); ctx.quadraticCurveTo(0, -152, -8, -158); ctx.fill();
    // boca
    if (p.mouth === 'open') {
      ctx.fillStyle = '#5b1f1f'; ctx.beginPath(); ctx.moveTo(-20, -194); ctx.quadraticCurveTo(0, -192, 20, -194); ctx.quadraticCurveTo(0, -164, -20, -194); ctx.fill();
      ctx.fillStyle = '#fff'; ctx.fillRect(-14, -194, 28, 5);
    } else { line(ctx, [[-16, -191], [0, -185], [16, -191]], '#7a3b2c', 3.5); }
    // auriculares
    ctx.strokeStyle = '#2a313c'; ctx.lineWidth = 16; ctx.lineCap = 'round';
    ctx.beginPath(); ctx.ellipse(0, -262, 98, 100, 0, Math.PI * 1.08, Math.PI * 1.92); ctx.stroke();
    ctx.strokeStyle = '#4a5563'; ctx.lineWidth = 4;
    ctx.beginPath(); ctx.ellipse(0, -262, 98, 100, 0, Math.PI * 1.3, Math.PI * 1.55); ctx.stroke();
    for (const s of [-1, 1]) {
      rr(ctx, s * 96 - 19, -282, 38, 66, 14); ctx.fillStyle = '#20262f'; ctx.fill();
      rr(ctx, s * 96 - 9, -268, 18, 38, 8); ctx.strokeStyle = s < 0 ? C.rojo : C.azul; ctx.lineWidth = 4;
      glow(ctx, ctx.strokeStyle, 6); ctx.stroke(); noGlow(ctx);
    }
    line(ctx, [[-96, -226], [-86, -190], [-50, -176], [-32, -180]], '#20262f', 6);
    ctx.fillStyle = C.azul; glow(ctx, C.azul, 8); ctx.beginPath(); ctx.arc(-30, -180, 6, 0, 7); ctx.fill(); noGlow(ctx);
    ctx.restore();
    ctx.restore();
  }
  function potiClip(ctx, clip, t) {
    ctx.save(); ctx.translate(GX, GY); ctx.scale(1.25, 1.25); ctx.translate(0, 0);
    const blink = (t % 1700) < 90;
    if (clip === 'entrada') { // cae del cielo, aterriza y saluda
      const fall = seg(t, 0, 520), land = seg(t, 520, 760), sal = seg(t, 800, 1500);
      const y = lerp(-760, 0, ei(fall));
      const sq = land > 0 ? Math.sin(land * Math.PI) * 0.18 : 0;
      shadow(ctx, 70 * (0.4 + 0.6 * fall), 0.35 * fall);
      if (land > 0 && land < 1) { // polvo
        for (let i = 0; i < 8; i++) { ctx.fillStyle = `rgba(140,191,255,${0.5 * (1 - land)})`; const s = i < 4 ? -1 : 1; ctx.beginPath(); ctx.arc(s * (60 + land * 90 + i % 4 * 18), -8 - (i % 4) * 6 * land, 8 * (1 - land) + 2, 0, 7); ctx.fill(); }
      }
      ctx.translate(0, y); ctx.scale(1 + sq, 1 - sq);
      const salute = Math.sin(clamp(sal * 1.2) * Math.PI);
      drawPoti(ctx, { armR: lerp(0.15, 2.7, salute), armL: fall < 1 ? 2.4 : 0.15, legs: fall < 1 ? 0.2 : 0, tilt: -0.06 * salute, mouth: land > 0 && land < 1 ? 'open' : 'smile', blink: sal > 0.9 && blink, brow: fall < 1 ? 6 : 0 });
    } else if (clip === 'celebracion') { // 2 saltos con brazos arriba (bucle 2000 ms)
      const ph = (t % 1000) / 1000;
      const jump = Math.max(0, Math.sin(ph * Math.PI * 2 - 0.3));
      const y = -72 * Math.pow(Math.sin(clamp((ph - 0.08) / 0.84) * Math.PI), 1);
      const sq = ph < 0.08 || ph > 0.92 ? 0.1 : 0;
      shadow(ctx, 70 * (1 + y / 300), 0.35);
      confetti(ctx, t, 2000, 26, 0, -280, 1);
      ctx.translate(0, y); ctx.scale(1 + sq, 1 - sq);
      const wave = Math.sin(t / 2000 * Math.PI * 8) * 0.25;
      drawPoti(ctx, { armL: 2.6 + wave, armR: 2.6 - wave, legs: y < -20 ? 0.18 : 0, mouth: 'open', happy: true, tilt: Math.sin(t / 2000 * Math.PI * 4) * 0.06, brow: 6 + jump * 0 });
    } else { // salida: saludo rápido y teletransporte con línea de escaneo
      const k = seg(t, 300, 950);
      const yy = lerp(-420, 0, eio(k));
      shadow(ctx, 70 * (1 - k), 0.35);
      ctx.save(); ctx.beginPath(); ctx.rect(-300, yy, 600, -yy + 40); ctx.clip();
      drawPoti(ctx, { armR: 2.7 * Math.sin(seg(t, 0, 500) * Math.PI), mouth: 'smile', happy: t > 150 && t < 450 });
      ctx.restore();
      if (k > 0 && k < 1) { ctx.save(); ctx.globalAlpha = Math.min(1, Math.sin(k * Math.PI) * 2); glow(ctx, C.azulC, 25); ctx.fillStyle = C.azulC; ctx.fillRect(-130, yy - 2, 260, 4); ctx.restore(); }
    }
    ctx.restore();
  }

  /* --- Personaje 2: VOLTIO (dron explorador) --- */
  function drawDron(ctx, p, t) {
    ctx.save(); ctx.rotate(p.rot || 0);
    // brazos y rotores
    for (const s of [-1, 1]) {
      line(ctx, [[s * 50, -10], [s * 112, -40]], K.metalS, 12);
      rr(ctx, s * 112 - 18, -52, 36, 22, 8); ctx.fillStyle = K.metal; ctx.fill();
      ctx.fillStyle = s < 0 ? C.rojo : C.azul; glow(ctx, ctx.fillStyle, 8); ctx.fillRect(s * 112 - 4, -36, 8, 4); noGlow(ctx);
      const sp = t / 18 + s;
      ctx.fillStyle = 'rgba(200,215,235,0.28)'; ctx.beginPath(); ctx.ellipse(s * 112, -58, 58, 8, 0, 0, 7); ctx.fill();
      ctx.strokeStyle = 'rgba(220,230,245,0.75)'; ctx.lineWidth = 3;
      ctx.beginPath(); ctx.moveTo(s * 112 - Math.cos(sp) * 56, -58); ctx.lineTo(s * 112 + Math.cos(sp) * 56, -58); ctx.stroke();
    }
    // pinza
    line(ctx, [[0, 64], [0, 86]], K.metalS, 8);
    line(ctx, [[0, 86], [-14, 104]], K.metalS, 6); line(ctx, [[0, 86], [14, 104]], K.metalS, 6);
    // cuerpo
    const g = ctx.createRadialGradient(-24, -30, 10, 0, 0, 82);
    g.addColorStop(0, K.metalC); g.addColorStop(1, K.metalS);
    ctx.fillStyle = g; ctx.beginPath(); ctx.arc(0, 0, 76, 0, 7); ctx.fill();
    ctx.strokeStyle = '#4a5563'; ctx.lineWidth = 3; ctx.stroke();
    // franja roja
    ctx.save(); ctx.beginPath(); ctx.arc(0, 0, 76, 0, 7); ctx.clip();
    ctx.fillStyle = C.rojo; ctx.fillRect(-80, -62, 160, 10); ctx.restore();
    // antena
    line(ctx, [[18, -74], [30, -112]], K.metalS, 5);
    const lit = Math.floor(t / 400) % 2 === 0;
    ctx.fillStyle = lit ? C.rojoC : C.rojo; if (lit) glow(ctx, C.rojo, 14);
    ctx.beginPath(); ctx.arc(30, -116, 8, 0, 7); ctx.fill(); noGlow(ctx);
    // visor
    rr(ctx, -54, -30, 108, 56, 26); ctx.fillStyle = '#0b0f14'; ctx.fill(); ctx.strokeStyle = C.borde; ctx.lineWidth = 3; ctx.stroke();
    ctx.save(); glow(ctx, C.azul, 18); ctx.fillStyle = C.azulC; ctx.strokeStyle = C.azulC;
    const ex = p.look || 0;
    if (p.happy) { line(ctx, [[-30 + ex, 6], [-16 + ex, -10], [-2 + ex, 6]], C.azulC, 7); line(ctx, [[4 + ex, 6], [18 + ex, -10], [32 + ex, 6]], C.azulC, 7); }
    else if (p.blink) { ctx.fillRect(-26 + ex, -2, 52, 6); }
    else { ctx.beginPath(); ctx.ellipse(ex, -2, 18, 18 * (p.eyeS || 1), 0, 0, 7); ctx.fill(); ctx.fillStyle = '#fff'; ctx.beginPath(); ctx.arc(ex + 6, -8, 5, 0, 7); ctx.fill(); }
    ctx.restore();
    // remaches y DP
    txt(ctx, 'V-01', 0, 36, 13, '#7d8896', true, FM, 'center');
    ctx.restore();
  }
  function dronClip(ctx, clip, t) {
    ctx.save(); ctx.translate(GX, GY); ctx.scale(1.25, 1.25); ctx.translate(0, 0);
    const hover = Math.sin(t / 2000 * Math.PI * 4) * 10;
    const blink = (t % 1900) < 100;
    let x = 0, y = -260 + hover, rot = 0, happy = false, look = 0;
    if (clip === 'entrada') {
      const k = seg(t, 0, 1100);
      x = lerp(520, 0, eback(k)); rot = lerp(-0.45, 0, eo(k)) + Math.sin(k * Math.PI) * -0.1; look = lerp(-14, 0, k);
      y = -260 + hover + lerp(-120, 0, eo(k));
    } else if (clip === 'celebracion') {
      const ph = t % 2000;
      const roll = eio(seg(ph, 300, 1100)) * Math.PI * 2;
      rot = roll; happy = true;
      y = -260 + hover - Math.sin(seg(ph, 300, 1100) * Math.PI) * 60;
      confetti(ctx, t, 2000, 22, 0, -330, 0.9);
    } else {
      const k = seg(t, 100, 1000);
      rot = lerp(0, -0.5, eo(k)); x = lerp(0, -420, ei(k)); y = -260 + hover - 520 * ei(k); look = -14 * k;
    }
    const hgt = -y; shadow(ctx, 80 * clamp(1.3 - (hgt - 200) / 500, 0.2, 1.2), 0.3 * clamp(1.4 - (hgt - 200) / 400, 0, 1));
    ctx.translate(x, y); drawDron(ctx, { rot, happy, blink: !happy && blink, look }, t);
    ctx.restore();
  }

  /* --- Personaje 3: REX-9 (perro robot táctico, de perfil) --- */
  function drawRex(ctx, p, t) {
    ctx.save();
    const legA = p.legA || 0;
    const legs = [[-58, 1], [-34, -1], [52, -1], [76, 1]];
    const leg = (lx, ph, back) => {
      const a = Math.sin(legA + ph * Math.PI / 2 + (back ? Math.PI : 0)) * (p.run ? 0.6 : 0) + (p.legFold || 0) * (lx < 0 ? 1 : -1);
      ctx.save(); ctx.translate(lx, -96); ctx.rotate(a);
      line(ctx, [[0, 0], [0, 42]], back ? K.metalS : K.metal, 16);
      ctx.translate(0, 42); ctx.rotate(-a * 0.8 + (p.legFold || 0) * 0.8 * (lx < 0 ? -1 : 1));
      line(ctx, [[0, 0], [0, 40]], back ? K.metalS : K.metal, 12);
      rr(ctx, -10, 36, 24, 12, 5); ctx.fillStyle = back ? '#14181f' : '#20262f'; ctx.fill();
      ctx.restore();
    };
    leg(-34, 1, true); leg(76, 1, true);
    // cola antena
    const wag = Math.sin(t / (p.wagFast ? 70 : 180)) * 0.5;
    ctx.save(); ctx.translate(-92, -150); ctx.rotate(-0.8 + wag);
    line(ctx, [[0, 0], [0, -56]], K.metalS, 5);
    ctx.fillStyle = C.rojoC; glow(ctx, C.rojo, 10); ctx.beginPath(); ctx.arc(0, -60, 7, 0, 7); ctx.fill(); noGlow(ctx);
    ctx.restore();
    // cuerpo
    rr(ctx, -100, -170, 200, 82, 30); ctx.fillStyle = K.metal; ctx.fill();
    rr(ctx, -100, -170, 200, 30, [30, 30, 0, 0]); ctx.fillStyle = K.metalC; ctx.fill();
    ctx.fillStyle = C.azul; glow(ctx, C.azul, 8); ctx.fillRect(-70, -122, 90, 5); noGlow(ctx);
    txt(ctx, 'REX-9', 50, -128, 14, '#7d8896', true, FM, 'center');
    leg(-58, 0, false); leg(52, 0, false);
    // cuello + collar
    ctx.save(); ctx.translate(92, -160); ctx.rotate(p.head || 0);
    rr(ctx, -16, -40, 32, 50, 10); ctx.fillStyle = K.metal; ctx.fill();
    ctx.fillStyle = C.rojo; ctx.fillRect(-18, -6, 36, 9);
    // cabeza
    ctx.translate(16, -62);
    rr(ctx, -40, -36, 86, 64, 18); ctx.fillStyle = K.metalC; ctx.fill();
    rr(ctx, 30, -10, 46, 36, [4, 14, 14, 4]); ctx.fillStyle = K.metal; ctx.fill(); // hocico
    ctx.fillStyle = '#0b0f14'; ctx.beginPath(); ctx.arc(72, -2, 7, 0, 7); ctx.fill();
    if (p.mouth) { ctx.fillStyle = '#0b0f14'; ctx.beginPath(); ctx.moveTo(34, 26); ctx.lineTo(74, 26); ctx.lineTo(64, 40); ctx.lineTo(40, 40); ctx.fill(); ctx.fillStyle = C.rojoC; ctx.fillRect(48, 32, 12, 8); }
    // orejas
    const ear = p.ears || 0;
    for (const [ex, c] of [[-26, K.metalS], [-6, K.metal]]) {
      ctx.save(); ctx.translate(ex, -34); ctx.rotate(-0.15 - ear);
      ctx.fillStyle = c; ctx.beginPath(); ctx.moveTo(-12, 0); ctx.lineTo(4, -44); ctx.lineTo(16, 0); ctx.fill(); ctx.restore();
    }
    // visor
    rr(ctx, -8, -22, 46, 18, 9); ctx.fillStyle = '#0b0f14'; ctx.fill();
    ctx.save(); glow(ctx, C.azul, 14);
    if (p.happy) line(ctx, [[6, -8], [16, -18], [26, -8]], C.azulC, 5);
    else if (p.blink) { ctx.fillStyle = C.azulC; ctx.fillRect(6, -14, 22, 3); }
    else { ctx.fillStyle = C.azulC; ctx.beginPath(); ctx.arc(18, -13, 6, 0, 7); ctx.fill(); }
    ctx.restore();
    ctx.restore();
    ctx.restore();
  }
  function rexClip(ctx, clip, t) {
    ctx.save(); ctx.translate(GX, GY); ctx.scale(1.3, 1.3); ctx.translate(-45, 0);
    const blink = (t % 2100) < 110;
    if (clip === 'entrada') {
      const run = seg(t, 0, 800), skid = seg(t, 800, 1100);
      const x = lerp(-560, 0, eo(run)) + Math.sin(skid * Math.PI) * 14;
      shadow(ctx, 110, 0.32);
      if (skid > 0 && skid < 1) for (let i = 0; i < 7; i++) { ctx.fillStyle = `rgba(200,210,225,${0.45 * (1 - skid)})`; ctx.beginPath(); ctx.arc(x - 30 + 110 - i * 20 - skid * 40, -10 - rnd(i) * 20 * skid, 9 * (1 - skid) + 3, 0, 7); ctx.fill(); }
      const bob = run < 1 ? -Math.abs(Math.sin(t / 60)) * 10 : 0;
      ctx.translate(x, bob); ctx.rotate(skid > 0 ? -0.08 * Math.sin(skid * Math.PI) : 0);
      drawRex(ctx, { run: run < 1, legA: t / 60, head: skid > 0 ? -0.1 * Math.sin(skid * Math.PI) : 0, ears: run < 1 ? 0.4 : 0, blink: run >= 1 && blink, wagFast: skid >= 1 }, t);
    } else if (clip === 'celebracion') {
      const ph = (t % 1000) / 1000;
      const y = -110 * Math.sin(clamp((ph - 0.1) / 0.8) * Math.PI);
      shadow(ctx, 110 * (1 + y / 400), 0.32);
      confetti(ctx, t, 2000, 20, 120, -260, 0.9);
      // bocadillo
      const bp = (t % 2000) / 2000;
      if (bp < 0.6) {
        const s = eback(clamp(bp * 5)); ctx.save(); ctx.translate(190, -380 + y * 0.3); ctx.scale(s, s);
        rr(ctx, -62, -30, 124, 52, 14); ctx.fillStyle = '#11161d'; ctx.fill(); ctx.strokeStyle = C.borde; ctx.lineWidth = 3; ctx.stroke();
        ctx.fillStyle = '#11161d'; ctx.beginPath(); ctx.moveTo(-20, 20); ctx.lineTo(-38, 44); ctx.lineTo(-2, 21); ctx.fill();
        txt(ctx, '¡GUAU!', 0, -18, 26, '#fff', true, F, 'center'); ctx.restore();
      }
      ctx.translate(0, y); ctx.rotate(-0.12 * Math.sin(clamp((ph - 0.1) / 0.8) * Math.PI));
      drawRex(ctx, { legFold: y < -10 ? 0.5 : 0, head: -0.15, mouth: true, happy: true, ears: 0.3, wagFast: true }, t);
    } else {
      const k = seg(t, 150, 1000);
      shadow(ctx, 110 * (1 - k * 0.5), 0.32 * (1 - k));
      ctx.translate(lerp(0, 600, ei(k)), -Math.abs(Math.sin(t / 60)) * 10 * (k > 0 ? 1 : 0));
      drawRex(ctx, { run: k > 0, legA: t / 55, ears: 0.4, head: 0.05 }, t);
    }
    ctx.restore();
  }

  /* --- Personaje 4: CHISPA (espíritu de energía con casco táctico) --- */
  function drawChispa(ctx, p, t) {
    ctx.save(); ctx.scale(p.sx || 1, p.sy || 1);
    // aura
    const g = ctx.createRadialGradient(0, -10, 10, 0, -10, 150);
    g.addColorStop(0, 'rgba(140,191,255,0.45)'); g.addColorStop(1, 'rgba(74,155,224,0)');
    ctx.fillStyle = g; ctx.beginPath(); ctx.arc(0, -10, 150, 0, 7); ctx.fill();
    // cuerpo gota
    const b = ctx.createRadialGradient(-20, -10, 6, 0, 10, 95);
    b.addColorStop(0, '#e9f4ff'); b.addColorStop(0.45, '#8cbfff'); b.addColorStop(1, '#2f6fb8');
    ctx.fillStyle = b; ctx.beginPath();
    ctx.moveTo(0, 90); ctx.bezierCurveTo(70, 90, 88, 30, 80, -10); ctx.bezierCurveTo(74, -60, 30, -84, 0, -84);
    ctx.bezierCurveTo(-30, -84, -74, -60, -80, -10); ctx.bezierCurveTo(-88, 30, -70, 90, 0, 90); ctx.fill();
    // llamita de cola
    const fl = Math.sin(t / 90) * 6;
    ctx.fillStyle = '#8cbfff'; ctx.beginPath(); ctx.moveTo(-26, 82); ctx.quadraticCurveTo(0 + fl, 140, 26, 82); ctx.fill();
    // núcleo rojo
    ctx.save(); glow(ctx, C.rojo, 18); ctx.fillStyle = C.rojoC; ctx.beginPath();
    const hb = 1 + Math.sin(t / 160) * 0.12; ctx.translate(0, 46); ctx.scale(hb, hb);
    ctx.moveTo(0, 8); ctx.bezierCurveTo(-16, -4, -10, -16, 0, -8); ctx.bezierCurveTo(10, -16, 16, -4, 0, 8); ctx.fill(); ctx.restore();
    // ojos
    for (const s of [-1, 1]) {
      if (p.happy) { line(ctx, [[s * 28 - 12, 4], [s * 28, -8], [s * 28 + 12, 4]], '#0d1a2b', 6); continue; }
      if (p.blink) { line(ctx, [[s * 28 - 12, 0], [s * 28 + 12, 0]], '#0d1a2b', 5); continue; }
      ctx.fillStyle = '#0d1a2b'; ctx.beginPath(); ctx.ellipse(s * 28, -2, 12, 17, 0, 0, 7); ctx.fill();
      ctx.fillStyle = '#fff'; ctx.beginPath(); ctx.arc(s * 28 + 4, -8, 5, 0, 7); ctx.fill();
    }
    if (p.mouth) { ctx.fillStyle = '#0d1a2b'; ctx.beginPath(); ctx.arc(0, 18, 10, 0, Math.PI); ctx.fill(); }
    else line(ctx, [[-8, 18], [0, 23], [8, 18]], '#0d1a2b', 4);
    // casco
    ctx.save(); ctx.translate(0, -50);
    ctx.fillStyle = K.casco; ctx.beginPath(); ctx.ellipse(0, 0, 90, 58, 0, Math.PI, 0); ctx.fill();
    rr(ctx, -98, -6, 196, 18, 9); ctx.fill();
    ctx.fillStyle = C.rojo; ctx.fillRect(-14, -58, 28, 52);
    ctx.fillStyle = C.azul; glow(ctx, C.azul, 8); ctx.fillRect(-90, -2, 30, 6); ctx.fillRect(60, -2, 30, 6); noGlow(ctx);
    // gafas subidas
    rr(ctx, -54, -42, 108, 26, 12); ctx.fillStyle = '#20262f'; ctx.fill();
    for (const s of [-1, 1]) { ctx.fillStyle = 'rgba(140,191,255,0.55)'; ctx.beginPath(); ctx.ellipse(s * 26, -29, 18, 9, 0, 0, 7); ctx.fill(); }
    ctx.restore();
    ctx.restore();
  }
  function chispaClip(ctx, clip, t) {
    ctx.save(); ctx.translate(GX, GY); ctx.scale(1.3, 1.3); ctx.translate(0, 0);
    const base = -230, bob = Math.sin(t / 2000 * Math.PI * 4) * 12;
    const blink = (t % 1600) < 90;
    if (clip === 'entrada') {
      const fall = seg(t, 0, 380), pop = seg(t, 380, 1200);
      if (fall < 1) { // chispa que baja
        const y = lerp(-700, base, ei(fall));
        ctx.save(); glow(ctx, C.azulC, 30); ctx.fillStyle = '#fff'; star(ctx, 0, y, 24); ctx.fill();
        ctx.strokeStyle = 'rgba(140,191,255,0.6)'; ctx.lineWidth = 6; ctx.beginPath(); ctx.moveTo(0, y - 10); ctx.lineTo(0, y - 140); ctx.stroke(); ctx.restore();
      } else {
        // anillo
        ctx.save(); ctx.globalAlpha = 1 - pop; ctx.strokeStyle = C.azulC; ctx.lineWidth = 6 * (1 - pop) + 1; glow(ctx, C.azulC, 20);
        ctx.beginPath(); ctx.ellipse(0, base, 40 + 200 * eo(pop), (40 + 200 * eo(pop)) * 0.6, 0, 0, 7); ctx.stroke(); ctx.restore();
        for (let i = 0; i < 10; i++) { const a = i / 10 * Math.PI * 2; const r = 40 + 170 * eo(pop); ctx.save(); ctx.globalAlpha = 1 - pop; ctx.fillStyle = i % 2 ? C.rojoC : C.azulC; star(ctx, Math.cos(a) * r, base + Math.sin(a) * r * 0.6, 9); ctx.fill(); ctx.restore(); }
        const s = eelastic(seg(t, 380, 1100));
        shadow(ctx, 70 * s, 0.25 * s);
        ctx.translate(0, base + bob * pop); drawChispa(ctx, { sx: s, sy: s, mouth: pop < 0.6, blink: pop > 0.9 && blink }, t);
      }
    } else if (clip === 'celebracion') {
      const ph = (t % 1000) / 1000;
      const y = -70 * Math.sin(ph * Math.PI);
      const spin = Math.cos(eio(seg(t % 2000, 1000, 1700)) * Math.PI * 2);
      shadow(ctx, 70 * (1 + y / 300), 0.25);
      ctx.save(); ctx.translate(0, base + y); sparks(ctx, t, 6, 150, C.azulC); ctx.restore();
      confetti(ctx, t, 2000, 16, 0, -330, 1);
      ctx.translate(0, base + y);
      drawChispa(ctx, { sx: spin * (1 + (ph < 0.06 ? 0.08 : 0)), sy: 1, happy: true, mouth: true }, t);
      ctx.save(); ctx.translate(0, 0); sparks(ctx, t + 500, 4, 120, C.rojoC, 1000); ctx.restore();
    } else {
      const k = seg(t, 0, 500), up = seg(t, 450, 1000);
      shadow(ctx, 70 * (1 - k), 0.25 * (1 - k));
      if (k < 1) {
        const s = lerp(1, 0.05, ei(k)); ctx.save(); ctx.translate(0, base + bob);
        drawChispa(ctx, { sx: s * (1 + 0.2 * Math.sin(k * Math.PI)), sy: s, happy: true }, t); ctx.restore();
      }
      if (k > 0.8) {
        const y = lerp(base, -760, ei(up));
        ctx.save(); glow(ctx, C.azulC, 30); ctx.fillStyle = '#fff'; star(ctx, 0, y, 22); ctx.fill();
        ctx.strokeStyle = 'rgba(140,191,255,0.6)'; ctx.lineWidth = 6; ctx.beginPath(); ctx.moveTo(0, y + 10); ctx.lineTo(0, y + 40 + 200 * up); ctx.stroke(); ctx.restore();
      }
    }
    ctx.restore();
  }

  const CHARS = {
    poti: { nombre: 'Comandante Poti', fn: potiClip, desc: 'Versión chibi del avatar de DarthPoti, con auriculares rojo/azul y parche DP. Cae del cielo, salta de alegría y se teletransporta.', clips: { entrada: 1500, celebracion: 2000, salida: 1000 } },
    voltio: { nombre: 'Voltio V-01', fn: dronClip, desc: 'Dron explorador con un ojo azul expresivo y antena roja. Entra volando, hace un tonel y sale disparado.', clips: { entrada: 1300, celebracion: 2000, salida: 1000 } },
    rex: { nombre: 'Rex-9', fn: rexClip, desc: 'Perro robot táctico con cola-antena. Llega corriendo y derrapa, salta ladrando ¡GUAU! y se va corriendo.', clips: { entrada: 1300, celebracion: 2000, salida: 1000 } },
    chispa: { nombre: 'Chispa', fn: chispaClip, desc: 'Espíritu de energía con casco táctico y núcleo rojo. Aparece de una chispa, gira entre destellos y se va como una estrella fugaz.', clips: { entrada: 1300, celebracion: 2000, salida: 1000 } },
  };

  G.ALERTATRON = { C, PANELS, CHARS, PANEL: { W: PW, H: PH, DUR, panel: { x: X, y: Y, w: W, h: H } }, CHAR: { W: CW, H: CH, anclaje: { x: GX, y: GY } }, DEF };
})(typeof window !== 'undefined' ? window : globalThis);
