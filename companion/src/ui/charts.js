// Canvas charts drawn the way the unit draws them: one bold trace, the band
// shaded with its edges in the accent colour, a dashed 2:1 line, the target dotted.

function css(name) { return getComputedStyle(document.documentElement).getPropertyValue(name).trim() || '#888'; }
const FONT = "13px Hyperlegible, system-ui, sans-serif";

export function setup(canvas) {
  const dpr = window.devicePixelRatio || 1;
  const r = canvas.getBoundingClientRect();
  const w = Math.max(10, Math.round(r.width)), h = Math.max(10, Math.round(r.height));
  if (canvas.width !== w * dpr || canvas.height !== h * dpr) { canvas.width = w * dpr; canvas.height = h * dpr; }
  const ctx = canvas.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);
  ctx.font = FONT;
  return { ctx, w, h };
}

const PAD = { l: 46, r: 14, t: 12, b: 26 };

function plotBox(w, h) { return { x: PAD.l, y: PAD.t, w: w - PAD.l - PAD.r, h: h - PAD.t - PAD.b }; }

function mhz(f, span) {
  const d = span < 2e5 ? 4 : span < 2e6 ? 3 : span < 2e7 ? 2 : 1;
  return (f / 1e6).toFixed(d);
}

function freqAxis(ctx, box, f0, f1) {
  ctx.fillStyle = css('--muted');
  ctx.textBaseline = 'top';
  const y = box.y + box.h + 6;
  ctx.textAlign = 'left'; ctx.fillText(mhz(f0, f1 - f0), box.x, y);
  ctx.textAlign = 'center'; ctx.fillText('MHz', box.x + box.w / 2, y);
  ctx.textAlign = 'right'; ctx.fillText(mhz(f1, f1 - f0), box.x + box.w, y);
}

function dashedV(ctx, x, y0, y1, on, off) {
  ctx.setLineDash([on, off]); ctx.beginPath(); ctx.moveTo(x, y0); ctx.lineTo(x, y1); ctx.stroke(); ctx.setLineDash([]);
}

/**
 * SWR against frequency.
 * opts: freqs, swr, bandLo, bandHi, bandName, target, dip, marker (index), ref {freqs, swr}, top (max SWR)
 */
export function drawSwr(canvas, o) {
  const { ctx, w, h } = setup(canvas);
  const box = plotBox(w, h);
  const f0 = o.freqs[0], f1 = o.freqs[o.freqs.length - 1];
  if (!(f1 > f0)) return null;
  const top = o.top || 5;
  const X = (f) => box.x + (f - f0) / (f1 - f0) * box.w;
  const Y = (s) => box.y + box.h - (Math.min(Math.max(s, 1), top) - 1) / (top - 1) * box.h;

  if (o.bandHi > o.bandLo) {
    ctx.fillStyle = css('--band-fill');
    const a = Math.max(box.x, X(o.bandLo)), b = Math.min(box.x + box.w, X(o.bandHi));
    if (b > a) ctx.fillRect(a, box.y, b - a, box.h);
  }
  // SWR grid: 1.5, 2 (dashed green), 3
  ctx.lineWidth = 1;
  ctx.fillStyle = css('--muted'); ctx.textAlign = 'right'; ctx.textBaseline = 'middle';
  for (const s of [1, 1.5, 2, 3, 4, 5, 7, 10].filter((s) => s <= top)) {
    const y = Math.round(Y(s)) + .5;
    if (s === 2) {
      ctx.strokeStyle = css('--two-line'); ctx.setLineDash([4, 3]);
      ctx.beginPath(); ctx.moveTo(box.x, y); ctx.lineTo(box.x + box.w, y); ctx.stroke(); ctx.setLineDash([]);
      ctx.fillStyle = css('--two-line'); ctx.fillText('2:1', box.x - 8, y); ctx.fillStyle = css('--muted');
    } else {
      ctx.strokeStyle = css('--rule');
      ctx.beginPath(); ctx.moveTo(box.x, y); ctx.lineTo(box.x + box.w, y); ctx.stroke();
      ctx.fillText(String(s), box.x - 8, y);
    }
  }
  ctx.strokeStyle = css('--border'); ctx.strokeRect(box.x + .5, box.y + .5, box.w - 1, box.h - 1);

  if (o.bandHi > o.bandLo) {
    ctx.strokeStyle = css('--accent');
    for (const f of [o.bandLo, o.bandHi]) if (f >= f0 && f <= f1) { const x = Math.round(X(f)) + .5; ctx.beginPath(); ctx.moveTo(x, box.y); ctx.lineTo(x, box.y + box.h); ctx.stroke(); }
    if (o.bandName && o.bandLo >= f0) { ctx.fillStyle = css('--accent-text'); ctx.textAlign = 'left'; ctx.textBaseline = 'top'; ctx.fillText(o.bandName, X(o.bandLo) + 5, box.y + 5); }
  }
  if (o.target >= f0 && o.target <= f1) { ctx.strokeStyle = css('--accent'); dashedV(ctx, Math.round(X(o.target)) + .5, box.y, box.y + box.h, 2, 3); }

  ctx.save();
  ctx.beginPath(); ctx.rect(box.x, box.y, box.w, box.h); ctx.clip();
  if (o.ref && o.ref.freqs?.length > 1) {
    ctx.strokeStyle = css('--muted'); ctx.lineWidth = 1.25;
    line(ctx, o.ref.freqs.map(X), o.ref.swr.map(Y));
  }
  ctx.strokeStyle = css('--trace'); ctx.lineWidth = 2.5; ctx.lineJoin = 'round';
  line(ctx, o.freqs.map(X), o.swr.map(Y));
  ctx.restore();

  if (o.dip >= f0 && o.dip <= f1) { ctx.fillStyle = css('--strong'); ctx.fillRect(Math.round(X(o.dip)) - 1, box.y, 2, box.h); }
  if (o.marker != null) markerAt(ctx, box, X(o.freqs[o.marker]), Y(o.swr[o.marker]));
  freqAxis(ctx, box, f0, f1);
  return { box, indexAtX: (px) => idx(px, box, o.freqs.length) };
}

function line(ctx, xs, ys) {
  ctx.beginPath();
  let pen = false;
  for (let i = 0; i < xs.length; i++) {
    if (!isFinite(ys[i])) { pen = false; continue; }
    if (!pen) { ctx.moveTo(xs[i], ys[i]); pen = true; } else ctx.lineTo(xs[i], ys[i]);
  }
  ctx.stroke();
}

function markerAt(ctx, box, x, y) {
  ctx.strokeStyle = css('--strong'); ctx.lineWidth = 1;
  ctx.beginPath(); ctx.moveTo(Math.round(x) + .5, box.y); ctx.lineTo(Math.round(x) + .5, box.y + box.h); ctx.stroke();
  ctx.fillStyle = css('--strong');
  ctx.beginPath(); ctx.moveTo(x, y - 9); ctx.lineTo(x + 7, y - 18); ctx.lineTo(x - 7, y - 18); ctx.closePath(); ctx.fill();
}

function idx(px, box, n) {
  const t = (px - box.x) / box.w;
  return Math.max(0, Math.min(n - 1, Math.round(t * (n - 1))));
}

/** Smith chart. opts: s11 [[re,im]], marker */
export function drawSmith(canvas, o) {
  const { ctx, w, h } = setup(canvas);
  const R = Math.min(w, h) / 2 - 18;
  const cx = w / 2, cy = h / 2;
  const P = (g) => [cx + g[0] * R, cy - g[1] * R];
  ctx.strokeStyle = css('--rule'); ctx.lineWidth = 1;
  // constant resistance circles
  for (const r of [0.2, 0.5, 1, 2, 5]) {
    const c = r / (1 + r), rad = 1 / (1 + r);
    ctx.beginPath(); ctx.arc(cx + c * R, cy, rad * R, 0, 2 * Math.PI); ctx.stroke();
  }
  // constant reactance arcs, clipped to the unit circle
  ctx.save(); ctx.beginPath(); ctx.arc(cx, cy, R, 0, 2 * Math.PI); ctx.clip();
  for (const x of [0.2, 0.5, 1, 2, 5]) for (const s of [1, -1]) {
    ctx.beginPath(); ctx.arc(cx + R, cy - s * R / x, R / x, 0, 2 * Math.PI); ctx.stroke();
  }
  ctx.beginPath(); ctx.moveTo(cx - R, cy); ctx.lineTo(cx + R, cy); ctx.stroke();
  // SWR 2 circle
  ctx.strokeStyle = css('--two-line'); ctx.setLineDash([4, 3]);
  ctx.beginPath(); ctx.arc(cx, cy, R / 3, 0, 2 * Math.PI); ctx.stroke(); ctx.setLineDash([]);
  ctx.restore();
  ctx.strokeStyle = css('--border'); ctx.beginPath(); ctx.arc(cx, cy, R, 0, 2 * Math.PI); ctx.stroke();
  ctx.fillStyle = css('--muted'); ctx.textAlign = 'center'; ctx.textBaseline = 'bottom';
  ctx.fillText('50 Ω', cx, cy - 4);
  ctx.fillStyle = css('--two-line'); ctx.textAlign = 'left'; ctx.fillText('2:1', cx + R / 3 + 4, cy - 4);
  if (o.s11?.length) {
    ctx.strokeStyle = css('--trace'); ctx.lineWidth = 2.5; ctx.lineJoin = 'round';
    const pts = o.s11.map(P);
    line(ctx, pts.map((p) => p[0]), pts.map((p) => p[1]));
    if (o.marker != null) {
      const [x, y] = pts[o.marker];
      ctx.fillStyle = css('--strong'); ctx.beginPath(); ctx.arc(x, y, 5, 0, 2 * Math.PI); ctx.fill();
    }
  }
  // nearest point to a mouse position
  return {
    indexAtXY: (px, py) => {
      if (!o.s11?.length) return null;
      let best = 0, bd = Infinity;
      o.s11.forEach((g, i) => { const [x, y] = P(g); const d = (x - px) ** 2 + (y - py) ** 2; if (d < bd) { bd = d; best = i; } });
      return best;
    },
  };
}

/** R and X against frequency. opts: freqs, r, x, marker */
export function drawRX(canvas, o) {
  const { ctx, w, h } = setup(canvas);
  const box = plotBox(w, h);
  const f0 = o.freqs[0], f1 = o.freqs[o.freqs.length - 1];
  if (!(f1 > f0)) return null;
  const vals = [...o.r, ...o.x].filter(isFinite);
  let lim = Math.max(100, ...vals.map(Math.abs));
  lim = Math.min(1000, Math.ceil(lim / 50) * 50);
  const X = (f) => box.x + (f - f0) / (f1 - f0) * box.w;
  const Y = (v) => box.y + box.h / 2 - Math.max(-lim, Math.min(lim, v)) / lim * (box.h / 2);
  ctx.lineWidth = 1; ctx.fillStyle = css('--muted'); ctx.textAlign = 'right'; ctx.textBaseline = 'middle';
  for (const v of [-lim, -lim / 2, 0, lim / 2, lim]) {
    const y = Math.round(Y(v)) + .5;
    ctx.strokeStyle = v === 0 ? css('--border') : css('--rule');
    ctx.beginPath(); ctx.moveTo(box.x, y); ctx.lineTo(box.x + box.w, y); ctx.stroke();
    ctx.fillText(String(Math.round(v)), box.x - 8, y);
  }
  const y50 = Math.round(Y(50)) + .5;
  ctx.strokeStyle = css('--two-line'); ctx.setLineDash([4, 3]);
  ctx.beginPath(); ctx.moveTo(box.x, y50); ctx.lineTo(box.x + box.w, y50); ctx.stroke(); ctx.setLineDash([]);
  ctx.strokeStyle = css('--border'); ctx.strokeRect(box.x + .5, box.y + .5, box.w - 1, box.h - 1);
  ctx.save(); ctx.beginPath(); ctx.rect(box.x, box.y, box.w, box.h); ctx.clip();
  ctx.lineWidth = 2.5; ctx.lineJoin = 'round';
  ctx.strokeStyle = css('--trace'); line(ctx, o.freqs.map(X), o.r.map(Y));
  ctx.strokeStyle = css('--good'); line(ctx, o.freqs.map(X), o.x.map(Y));
  ctx.restore();
  ctx.textAlign = 'left'; ctx.textBaseline = 'top';
  ctx.fillStyle = css('--trace'); ctx.fillText('R', box.x + 8, box.y + 6);
  ctx.fillStyle = css('--good'); ctx.fillText('jX', box.x + 26, box.y + 6);
  if (o.marker != null) markerAt(ctx, box, X(o.freqs[o.marker]), Y(o.r[o.marker]));
  freqAxis(ctx, box, f0, f1);
  return { box, indexAtX: (px) => idx(px, box, o.freqs.length) };
}

/** A meter from SWR 1 (left) to 3 and up (right), as Tune Mode and the calibration check show it */
export function meterPos(swr) {
  if (swr <= 1) return 0;
  if (swr >= 3) return 1;
  return (swr - 1) / (swr + 1) * 2;
}
