/* Motore delle watchface: disegna a 200x228 e riduce ai 64 colori Pebble. */
(() => {
  const W = 200, H = 228, INK = '#000055', WHITE = '#FFFFFF';
  // I pastelli presenti nella palette Pebble
  const YEL = '#FFFFAA', MEL = '#FFAAAA', LAV = '#FFAAFF', BLU = '#AAAAFF', CEL = '#AAFFFF', MIN = '#AAFFAA';
  const SETS = [[MEL, YEL, CEL, BLU], [CEL, LAV, YEL, MEL], [BLU, MIN, MEL, YEL], [YEL, CEL, LAV, MIN], [LAV, BLU, MIN, YEL], [MIN, MEL, BLU, LAV]];
  const TIMES = ['1008', '1009', '1234', '1806', '1957', '2045'];
  const at = (a, i) => a[((i % a.length) + a.length) % a.length];

  // Cifre come poligoni (sul Pebble: GPath), griglia 6x10
  const L = [[1, 0], [2, 0], [2, 10], [1, 10], [0, 9], [0, 1]], R = [[4, 0], [5, 0], [6, 1], [6, 9], [5, 10], [4, 10]];
  const T = [[1.5, 0], [4.5, 0], [4.5, 2], [1.5, 2]], B = [[1.5, 8], [4.5, 8], [4.5, 10], [1.5, 10]];
  const SIX = [[[2.6, 0], [5, 0], [2, 4.6], [2, 10], [1, 10], [0, 9], [0, 4.6]], [[1.4, 4], [5, 4], [6, 5], [6, 9], [5, 10], [1.4, 10], [1.4, 8], [4, 8], [4, 6], [1.4, 6]]];
  const D = [
    [L, R, T, B],
    [[[0.9, 2], [2.9, 0], [4.4, 0], [4.4, 10], [2.2, 10], [2.2, 3.1], [0.9, 4]]],
    [[[0, 3], [0, 1], [1, 0], [5, 0], [6, 1], [6, 4.4], [2.6, 8], [6, 8], [6, 10], [0, 10], [0, 7.6], [4, 3.6], [4, 2], [2, 2], [2, 3]]],
    [[[0, 0], [6, 0], [6, 1.8], [4.2, 4], [5, 4], [6, 5], [6, 9], [5, 10], [0, 10], [0, 8], [4, 8], [4, 6], [1.4, 6], [1.4, 4.4], [3.4, 2], [0, 2]]],
    [[[2.6, 0], [4.7, 0], [2.2, 5.6], [6, 5.6], [6, 7.6], [0, 7.6], [0, 5.8]], [[3.6, 3.6], [5.6, 3.6], [5.6, 10], [3.6, 10]]],
    [[[0, 0], [6, 0], [6, 2], [2, 2], [2, 3.8], [5, 3.8], [6, 4.8], [6, 9], [5, 10], [0, 10], [0, 8], [4, 8], [4, 5.8], [0, 5.8]]],
    SIX,
    [[[0, 0], [6, 0], [6, 2], [3, 10], [0.8, 10], [3.7, 2], [0, 2]]],
    [L, R, T, B, [[1.5, 4], [4.5, 4], [4.5, 6], [1.5, 6]]],
    SIX.map(p => p.map(([x, y]) => [6 - x, 10 - y]))
  ];

  const clamp = x => Math.max(0, Math.min(1, x));
  const seg = (p, a, b) => clamp((p - a) / (b - a));
  const lerp = (a, b, t) => a + (b - a) * t;
  const io = t => t < .5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
  const out = t => 1 - Math.pow(1 - t, 3);
  const back = t => t <= 0 ? 0 : t >= 1 ? 1 : 1 + 2.7 * Math.pow(t - 1, 3) + 1.7 * Math.pow(t - 1, 2);

  function poly(c, pts) { c.beginPath(); pts.forEach(([x, y], i) => i ? c.lineTo(x, y) : c.moveTo(x, y)); c.closePath(); }
  function ngon(c, x, y, r, n, rot = 0, inner = 0) {
    const pts = [], m = inner ? n * 2 : n;
    for (let i = 0; i < m; i++) { const a = rot + i * 2 * Math.PI / m, q = inner && i % 2 ? r * inner : r; pts.push([x + q * Math.cos(a), y + q * Math.sin(a)]); }
    poly(c, pts);
  }
  function digit(c, d, x, y, h, o = {}) {
    const s = h / 10, sx = o.sx ?? 1, sy = o.sy ?? 1;
    if (Math.abs(sx) < .04 || Math.abs(sy) < .04) return;
    c.save(); c.translate(x, y); c.rotate(o.rot || 0); c.transform(1, 0, -(o.skew || 0), 1, 0, 0);
    c.scale(s * sx, s * sy); c.translate(-3, -5);
    if (o.line) { c.strokeStyle = o.line; c.lineWidth = 2 * (o.lw || 4) / s; c.lineJoin = 'miter'; c.miterLimit = 3; D[d].forEach(p => { poly(c, p); c.stroke(); }); }
    c.fillStyle = o.fill || INK; D[d].forEach(p => { poly(c, p); c.fill(); });
    c.restore();
  }
  function label(c, s, x, y, size, fill, rot = 0) {
    c.save(); c.translate(x, y); c.rotate(rot); c.fillStyle = fill; c.textAlign = 'center'; c.textBaseline = 'middle';
    c.font = '700 ' + size + 'px "Barlow Condensed", "Arial Narrow", Arial, sans-serif'; c.fillText(s, 0, 0); c.restore();
  }

  // 1. TAGLIO: fendenti diagonali
  const ANG = -.42;
  function taglioScene(c, i, dx, sq) {
    const s = at(SETS, i), t = at(TIMES, i), flip = i % 2 ? 1 : -1;
    c.fillStyle = s[0]; c.fillRect(0, 0, W, H);
    c.save(); c.translate(100, 114); c.rotate(ANG);
    c.fillStyle = s[1]; c.fillRect(-190, -30 + flip * 16, 380, 78);
    c.fillStyle = s[2]; c.fillRect(-190, 48 + flip * 16, 380, 26);
    c.fillStyle = s[3]; c.fillRect(-190, -42 + flip * 16, 380, 12);
    c.fillStyle = WHITE; c.fillRect(-190, -88 + flip * 10, 380, 14);
    c.restore();
    const vx = Math.cos(ANG) * dx, vy = Math.sin(ANG) * dx, o = { rot: -.1, skew: .1, sx: sq };
    digit(c, +t[0], 46 + vx, 66 + vy, 98, { ...o, fill: INK, line: WHITE, lw: 4 });
    digit(c, +t[1], 112 + vx, 59 + vy, 98, { ...o, fill: INK, line: WHITE, lw: 4 });
    digit(c, +t[2], 88 - vx, 167 - vy, 98, { ...o, fill: WHITE, line: INK, lw: 5 });
    digit(c, +t[3], 155 - vx, 160 - vy, 98, { ...o, fill: WHITE, line: INK, lw: 5 });
    poly(c, [[153, 12], [204, 4], [204, 58], [158, 66]]); c.fillStyle = INK; c.fill();
    label(c, 'MAR', 178, 23, 20, WHITE, -.1); label(c, '22', 180, 45, 30, WHITE, -.1);
  }
  function taglio(c, i, p) {
    taglioScene(c, i, 0, 1);
    if (p <= 0) return;
    const s = at(SETS, i + 1), bands = [];
    for (let b = 0; b < 6; b++) {
      const q = io(seg(p, b * .07, .5 + b * .07)), dir = b % 2 ? -1 : 1;
      bands.push({ y: -168 + b * 56, x: dir * (-250 + 430 * q), dir });
    }
    c.save(); c.translate(100, 114); c.rotate(ANG); c.beginPath();
    bands.forEach(b => c.rect(b.dir > 0 ? -400 : b.x, b.y, b.dir > 0 ? b.x + 400 : 400 - b.x, 57));
    c.rotate(-ANG); c.translate(-100, -114); c.clip();
    const k = back(seg(p, .35, 1));
    taglioScene(c, i + 1, (1 - k) * 110, 1);
    c.restore();
    c.save(); c.translate(100, 114); c.rotate(ANG);
    bands.forEach((b, n) => [[INK, 0, 16], [s[(n + 1) % 4], 16, 34], [WHITE, 50, 8]].forEach(([f, a, w]) => {
      c.fillStyle = f; c.fillRect(b.dir > 0 ? b.x + a : b.x - a - w, b.y, w + .5, 57);
    }));
    c.restore();
  }

  // 2. MOSAICO: onda di triangoli
  function mosaico(c, i, p) {
    c.fillStyle = INK; c.fillRect(0, 0, W, H);
    const cw = 50, ch = 57, hash = (k, x, y, h) => (k * 5 + x * 3 + y * 7 + h * 2 + x * y) % 4;
    for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) for (let h = 0; h < 2; h++) {
      const d = (x + y + h * .5) / 6.5, q = seg(p, d * .55, d * .55 + .45), nw = q >= .5, k = nw ? i + 1 : i;
      const sc = nw ? back((q - .5) * 2) : 1 - out(q * 2);
      if (sc <= .02) continue;
      const X = x * cw, Y = y * ch, slash = (x + y + k) % 2;
      const tri = slash ? (h ? [[X + cw, Y], [X + cw, Y + ch], [X, Y + ch]] : [[X, Y], [X + cw, Y], [X, Y + ch]])
        : (h ? [[X, Y], [X + cw, Y + ch], [X, Y + ch]] : [[X, Y], [X + cw, Y], [X + cw, Y + ch]]);
      const gx = (tri[0][0] + tri[1][0] + tri[2][0]) / 3, gy = (tri[0][1] + tri[1][1] + tri[2][1]) / 3, a = (1 - sc) * 1.6;
      const f = sc >= 1 ? 1.02 : sc;
      poly(c, tri.map(([u, v]) => { u -= gx; v -= gy; return [gx + f * (u * Math.cos(a) - v * Math.sin(a)), gy + f * (u * Math.sin(a) + v * Math.cos(a))]; }));
      c.fillStyle = at(SETS, k)[hash(k, x, y, h)]; c.fill();
    }
    [[50, 57], [150, 57], [50, 171], [150, 171]].forEach(([x, y], n) => {
      const d = [.15, .3, .3, .45][n], q = seg(p, d, d + .45), nw = q >= .5;
      const sx = nw ? back((q - .5) * 2) : 1 - out(q * 2);
      digit(c, +at(TIMES, nw ? i + 1 : i)[n], x, y, 88, { fill: n < 2 ? INK : WHITE, line: n < 2 ? WHITE : INK, lw: 5, sx, skew: (1 - sx) * .5 });
    });
    const a = io(p) * Math.PI;
    ngon(c, 100, 114, 25, 4, a); c.fillStyle = INK; c.fill(); label(c, '22', 100, 115, 22, WHITE);
  }

  // 3. ORBITA: le forme si ricompongono
  const COMP = [
    { c: [68, 68], q: [130, 160], t: [176, 40, 40, .3], s: [24, 178, 44, 2.6], b: [100, 114, -.6] },
    { c: [130, 66], q: [72, 162], t: [30, 44, 42, 2.2], s: [186, 186, 48, 4.1], b: [100, 114, .7] },
    { c: [76, 66], q: [122, 164], t: [22, 206, 46, 4.4], s: [178, 24, 46, 6.6], b: [100, 114, -1.3] }
  ];
  function orbita(c, i, p) {
    const A = at(COMP, i), Z = at(COMP, i + 1), sa = at(SETS, i), sb = at(SETS, i + 1), q = back(seg(p, .1, .95)), e = io(seg(p, 0, .8));
    const mix = (a, b, t) => a.map((v, k) => lerp(v, b[k], t));
    c.fillStyle = sa[0]; c.fillRect(0, 0, W, H);
    const C = mix(A.c, Z.c, q), Q = mix(A.q, Z.q, q), Tn = mix(A.t, Z.t, e), S = mix(A.s, Z.s, e), Bn = mix(A.b, Z.b, e), nw = p >= .5, s = nw ? sb : sa;
    if (p > 0) { c.fillStyle = sb[0]; c.beginPath(); c.arc(C[0], C[1], io(seg(p, .05, .7)) * 270, 0, 7); c.fill(); }
    c.save(); c.translate(Bn[0], Bn[1]); c.rotate(Bn[2] + e * Math.PI); c.fillStyle = WHITE; c.fillRect(-190, -13, 380, 26); c.restore();
    ngon(c, Tn[0], Tn[1], Tn[2], 3, Tn[3] + e * 4.19); c.fillStyle = s[3]; c.fill();
    c.save(); c.translate(S[0], S[1]); c.rotate(S[3] + e * Math.PI * 2); c.beginPath(); c.arc(0, 0, S[2], 0, Math.PI); c.closePath(); c.fillStyle = INK; c.fill(); c.restore();
    const sw = Math.sin(Math.PI * clamp(p));
    c.beginPath(); c.arc(C[0], C[1], 64 - 18 * sw, 0, 7); c.fillStyle = s[1]; c.fill();
    const tilt = lerp(i % 2 ? -.1 : .1, i % 2 ? .1 : -.1, e);
    ngon(c, Q[0], Q[1], 80 - 22 * sw, 4, Math.PI / 4 + tilt + e * Math.PI / 2); c.fillStyle = s[2]; c.fill();
    const f = p <= 0 || p >= 1 ? 1 : nw ? back(seg(p, .5, .95)) : 1 - out(seg(p, .1, .5)), t = at(TIMES, nw ? i + 1 : i);
    const g = 25;
    digit(c, +t[0], C[0] - g, C[1], 72, { sy: f }); digit(c, +t[1], C[0] + g, C[1], 72, { sy: f });
    const cs = Math.cos(tilt) * 27, sn = Math.sin(tilt) * 27;
    digit(c, +t[2], Q[0] - cs, Q[1] - sn, 78, { sy: f, rot: tilt }); digit(c, +t[3], Q[0] + cs, Q[1] + sn, 78, { sy: f, rot: tilt });
  }

  // 4. RITAGLIO: cifre su cartoncini che sbattono sullo schermo
  const POS = [[53, 58, -.16], [146, 64, .12], [54, 166, .1], [147, 170, -.14]];
  function ritaglio(c, i, p) {
    const sa = at(SETS, i), sb = at(SETS, i + 1);
    const star = (r, col, k) => { if (r > 1) { ngon(c, 100, 114, r, 12, k * .4, .62); c.fillStyle = col; c.fill(); } };
    c.fillStyle = INK; c.fillRect(0, 0, W, H);
    star(lerp(128, 480, io(seg(p, .05, .45))), sa[0], i + p * 2);
    if (p > 0) { star(480 * io(seg(p, .28, .62)), INK, i + p * 2); star(128 * back(seg(p, .42, .85)), sb[0], i + 1 - (1 - p) * 2); }
    const card = (k, n, x, y, rot, sc) => {
      const v = (k + n) % 4, col = at(SETS, k)[1 + (n + k) % 3], r = 53 * sc, sides = [4, 6, 40, 5][v], turn = [Math.PI / 4, 0, 0, -Math.PI / 2][v], rr = v === 0 ? r * 1.16 : r;
      ngon(c, x + 5, y + 6, rr + 4, sides, rot + turn); c.fillStyle = '#000000'; c.fill();
      ngon(c, x, y, rr + 4, sides, rot + turn); c.fillStyle = WHITE; c.fill();
      ngon(c, x, y, rr - 1, sides, rot + turn); c.fillStyle = col; c.fill();
      digit(c, +at(TIMES, k)[n], x, y + (v === 3 ? 3 : 0), 66 * sc, { rot });
    };
    if (p < .5) POS.forEach(([x, y, r], n) => { const q = Math.pow(seg(p, n * .04, .3 + n * .04), 2); if (q < 1) card(i, n, x + (x - 100) * q * 4, y + (y - 114) * q * 3.4, r + q * (n % 2 ? 2 : -2), 1); });
    if (p > .4) POS.forEach(([x, y, r], n) => { const q = seg(p, .44 + n * .08, .74 + n * .08); if (q > 0) card(i + 1, n, x, y, r + (1 - back(q)) * (n % 2 ? -.9 : .9), lerp(2.6, 1, back(q))); });
  }

  const KINDS = { taglio, mosaico, orbita, ritaglio };
  function draw(canvas, kind, i, p) {
    const c = canvas.getContext('2d', { willReadFrequently: true });
    c.setTransform(1, 0, 0, 1, 0, 0); c.save();
    if (p >= 1) { i++; p = 0; }
    KINDS[kind](c, i, p); c.restore();
    const im = c.getImageData(0, 0, W, H), d = im.data;
    for (let k = 0; k < d.length; k++) d[k] = Math.round(d[k] / 85) * 85;
    c.putImageData(im, 0, 0);
  }
  window.PebbleFaces = { draw, count: TIMES.length };
})();
