// Files a person can keep: Touchstone (.s1p) for other RF tools, CSV for spreadsheets.
import { swrOf, zOf, returnLoss } from './rf.js';

export function touchstone(freqs, s11, note = '') {
  const lines = ['! DipStick Companion', note ? '! ' + note : null, '! ' + new Date().toISOString(), '# Hz S RI R 50'].filter(Boolean);
  freqs.forEach((f, i) => lines.push(`${f} ${s11[i][0].toExponential(7)} ${s11[i][1].toExponential(7)}`));
  return lines.join('\n') + '\n';
}

export function csv(freqs, s11) {
  const rows = ['Frequency (Hz),SWR,Return loss (dB),R (ohm),X (ohm),S11 real,S11 imag'];
  freqs.forEach((f, i) => {
    const g = s11[i], z = zOf(g), s = swrOf(g);
    rows.push([f, isFinite(s) ? s.toFixed(3) : '', returnLoss(g).toFixed(2), z.r.toFixed(2), z.x.toFixed(2), g[0].toFixed(6), g[1].toFixed(6)].join(','));
  });
  return rows.join('\n') + '\n';
}

export function download(name, text, type = 'text/plain') {
  const blob = text instanceof Blob ? text : new Blob([text], { type });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = name;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

export function stamp() {
  const d = new Date();
  const p = (n) => String(n).padStart(2, '0');
  return `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}`;
}
