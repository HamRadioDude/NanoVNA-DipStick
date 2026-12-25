// RF maths and the DipStick antenna analysis, ported from the firmware
// (vna_modules/dt_analyzer.c, dt_screens.c) so the app reads the same as the unit.

export const SWR_OK = 2.0;      // DT_SWR_OK
export const FLAT_DELTA = 0.05; // DT_FLAT_DELTA

export function gammaMag(g) { return Math.hypot(g[0], g[1]); }

export function swrOf(g) {
  const m = gammaMag(g);
  if (m >= 1) return Infinity;
  return (1 + m) / (1 - m);
}

// Impedance from reflection, against z0 (the H4 calibrates against 50 ohm)
export function zOf(g, z0 = 50) {
  const [gr, gi] = g;
  const dr = 1 - gr, di = -gi;
  const d = dr * dr + di * di;
  if (d < 1e-12) return { r: Infinity, x: 0 };
  // (1+g)/(1-g)
  const nr = 1 + gr, ni = gi;
  return { r: z0 * (nr * dr + ni * di) / d, x: z0 * (ni * dr - nr * di) / d };
}

export function returnLoss(g) {
  const m = gammaMag(g);
  return m <= 0 ? Infinity : -20 * Math.log10(m);
}

export function phaseDeg(g) { return Math.atan2(g[1], g[0]) * 180 / Math.PI; }

// Re-reference a reflection measured against 50 ohm to another port impedance
export function rereference(g, z = 50) {
  if (z === 50) return g;
  const { r, x } = zOf(g, 50);
  if (!isFinite(r)) return [1, 0];
  const nr = r - z, mr = r + z, ml = mr * mr + x * x;
  return [(nr * mr + x * x) / ml, (x * mr - nr * x) / ml];
}

// Star rating by the SWR as shown (dt_stars)
export function stars(swr) {
  if (!(swr < 3.005)) return 0;
  return swr < 1.205 ? 5 : swr < 1.505 ? 4 : swr < 2.005 ? 3 : swr < 2.505 ? 2 : 1;
}

export function verdict(swr, flat = false) {
  if (flat) return { tag: 'Flat', tone: 'warn', note: 'no dip in this sweep' };
  if (swr <= 1.5) return { tag: 'Good', tone: 'good', note: 'under 1.5 : 1' };
  if (swr <= 2.0) return { tag: 'OK', tone: 'text', note: 'under 2 : 1' };
  return { tag: 'High', tone: 'warn', note: 'over 2 : 1' };
}

// Value at a frequency: nearest point, as the unit does (dt_at_freq)
export function indexAt(freqs, f) {
  const n = freqs.length;
  if (n < 2 || f <= freqs[0]) return 0;
  if (f >= freqs[n - 1]) return n - 1;
  return Math.round((f - freqs[0]) * (n - 1) / (freqs[n - 1] - freqs[0]));
}

function cross(freqs, swr, i, j, level) {
  const si = swr[i], sj = swr[j];
  let t = !isFinite(sj) ? 0 : (level - si) / (sj - si);
  t = Math.max(0, Math.min(1, t));
  return freqs[i] + Math.trunc(t * (freqs[j] - freqs[i]));
}

/**
 * Analyse an S11 sweep the way DipStick's Antenna Check does.
 * @param {number[]} freqs Hz
 * @param {Array<[number,number]>} s11 reflection, real/imag
 * @param {number} target Hz, where you'll operate
 */
export function analyze(freqs, s11, target, z0 = 50) {
  const n = freqs.length;
  const g = s11.map((v) => rereference(v, z0));
  const swr = g.map(swrOf);
  const out = { valid: true, open: false, flat: false, dipBelow: false, dipAbove: false, bwValid: false, bwEdgeLo: false, bwEdgeHi: false, swrCurve: swr };
  if (n < 3) return { ...out, valid: false };
  let imin = 0, smin = Infinity, smax = 0;
  for (let i = 0; i < n; i++) {
    if (swr[i] < smin) { smin = swr[i]; imin = i; }
    if (swr[i] > smax) smax = swr[i];
  }
  out.swr = smin;
  if (!isFinite(smin)) { out.open = true; return out; }
  if (smax - smin < FLAT_DELTA) out.flat = true;
  const zd = zOf(s11[imin], 50);
  out.r = zd.r; out.x = zd.x;
  out.fDip = freqs[imin];
  if (imin === 0) out.dipBelow = true;
  else if (imin === n - 1) out.dipAbove = true;
  else {
    const y0 = swr[imin - 1], y1 = smin, y2 = swr[imin + 1];
    const den = y0 - 2 * y1 + y2;
    if (isFinite(y0) && isFinite(y2) && den > 0) {
      const d = 0.5 * (y0 - y2) / den;
      const step = (freqs[n - 1] - freqs[0]) / (n - 1);
      if (d > -0.5 && d < 0.5) out.fDip = freqs[imin] + Math.trunc(d * step);
    }
  }
  if (smin <= SWR_OK) {
    let l = imin, r = imin;
    out.bwValid = true;
    while (l > 0 && swr[l - 1] <= SWR_OK) l--;
    while (r < n - 1 && swr[r + 1] <= SWR_OK) r++;
    if (l === 0) { out.bwLo = freqs[0]; out.bwEdgeLo = true; } else out.bwLo = cross(freqs, swr, l, l - 1, SWR_OK);
    if (r === n - 1) { out.bwHi = freqs[n - 1]; out.bwEdgeHi = true; } else out.bwHi = cross(freqs, swr, r, r + 1, SWR_OK);
    out.bw = out.bwHi - out.bwLo;
  }
  // At the target
  const it = indexAt(freqs, target);
  out.target = target;
  out.tSwr = swr[it];
  const zt = zOf(s11[it], 50);
  out.tR = zt.r; out.tX = zt.x;
  out.tRL = returnLoss(g[it]);
  out.stars = stars(out.tSwr);
  out.verdict = verdict(out.tSwr, out.flat);
  out.trim = trimHint(out);
  return out;
}

// SHORTEN / LENGTHEN line (dt_screens.c, Antenna Check action row)
export function trimHint(a) {
  if (!a.valid || a.open || a.flat) return null;
  if (a.dipBelow) return { dir: -1, text: 'Shorten', pct: null, note: 'dip is below the sweep' };
  if (a.dipAbove) return { dir: 1, text: 'Lengthen', pct: null, note: 'dip is above the sweep' };
  const ratio = a.fDip / a.target;
  const pct = (ratio < 1 ? 1 - ratio : ratio - 1) * 100;
  if (pct < 0.3) return { dir: 0, text: 'On target', pct: null, note: '' };
  const diff = Math.abs(a.fDip - a.target);
  return ratio < 1
    ? { dir: -1, text: 'Shorten', pct, diff, note: 'below target' }
    : { dir: 1, text: 'Lengthen', pct, diff, note: 'above target' };
}

// Formatting, as the unit shows it
export function fmtFreq(hz) {
  if (hz == null || !isFinite(hz)) return '-';
  const a = Math.abs(hz);
  if (a >= 1e9) return (hz / 1e9).toFixed(4) + ' GHz';
  if (a >= 1e6) return (hz / 1e6).toFixed(3) + ' MHz';
  if (a >= 1e3) return Math.round(hz / 1e3) + ' kHz';
  return Math.round(hz) + ' Hz';
}
export function fmtSwr(s) { return s < 9.995 ? s.toFixed(2) : 'HI'; }
export function fmtZ(r, x) {
  if (!isFinite(r)) return 'open';
  const sign = x < 0 ? '−' : '+';
  return `${r.toFixed(1)} ${sign} j${Math.abs(x).toFixed(1)} Ω`;
}

// Parse what a person types as a frequency: "14.175", "14.175 MHz", "7150k", "433.92M"
export function parseFreq(text, defaultUnit = 1e6) {
  const m = String(text).trim().toLowerCase().replace(/,/g, '.').match(/^([0-9]*\.?[0-9]+)\s*(g|ghz|m|mhz|k|khz|hz)?$/);
  if (!m) return null;
  const v = parseFloat(m[1]);
  const u = m[2];
  const mul = !u ? defaultUnit : u.startsWith('g') ? 1e9 : u.startsWith('m') ? 1e6 : u.startsWith('k') ? 1e3 : 1;
  return Math.round(v * mul);
}

// Cable length from an open-ended cable sweep: phase slope gives the round-trip delay
export function cableLength(freqs, s11, vf) {
  const n = freqs.length;
  if (n < 3) return null;
  let prev = Math.atan2(s11[0][1], s11[0][0]), acc = 0;
  const ph = [prev];
  for (let i = 1; i < n; i++) {
    const p = Math.atan2(s11[i][1], s11[i][0]);
    let d = p - prev;
    while (d > Math.PI) d -= 2 * Math.PI;
    while (d < -Math.PI) d += 2 * Math.PI;
    acc += d; ph.push(ph[0] + acc); prev = p;
  }
  // least squares slope of phase vs frequency
  let sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (let i = 0; i < n; i++) { const x = freqs[i]; sx += x; sy += ph[i]; sxx += x * x; sxy += x * ph[i]; }
  const slope = (n * sxy - sx * sy) / (n * sxx - sx * sx); // rad/Hz
  const delay = -slope / (2 * Math.PI); // round trip seconds
  const c = 299792458;
  const len = delay * c * vf / 2;
  const mags = s11.map(gammaMag);
  const avgMag = mags.reduce((a, b) => a + b, 0) / n;
  const lossDb = avgMag > 0 ? -20 * Math.log10(avgMag) / 2 : Infinity;
  return { lengthM: len, delayNs: delay * 1e9, lossDb };
}
