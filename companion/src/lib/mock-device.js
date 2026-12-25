// A simulated NanoVNA-H4 running DipStick DT-1.17, for demo mode and tests.
// It speaks the same byte stream as the firmware's USB shell (main.c): it echoes what
// it reads, answers each "\r" with "\r\n", the command's output, then "ch> ".
// The "antenna" on its port is a dipole model; nothing here is measured.

const enc = new TextEncoder();
const NL = '\r\n';

export const MOCK_INFO = [
  'Board: NanoVNA-H 4',
  '2019-2024 Copyright @DiSlord (based on @edy555 source)',
  'Licensed under GPL.',
  '  https://github.com/DiSlord/NanoVNA-D',
  'Dude Tested edition DT-1.17 (portrait screens)',
  '  Support DipStick: https://buymeacoffee.com/hamradiodude',
  'Donate support (NanoVNA-D, DiSlord):',
  '  WebMoney: Z313822869119',
  'Version: 1.2.52 [p:201, IF:12k, ADC:384k, Lcd:480x320]',
  'Build Time: Dec 15 2026 - 09:17:00',
  'Architecture: ARMv7E-M Core Variant: Cortex-M4F',
  '(simulated unit)',
];

// Antenna model: a half-wave dipole fed with coax. Near each odd resonance it behaves
// like a series RLC; the feed coax adds loss and turns the phase.
export function dipoleZ(f, { f0 = 14.12e6, r0 = 62 } = {}) {
  const w = f / f0;
  // resonances at 1, 3, 5 x f0 with rising resistance
  let best = null;
  for (const k of [1, 3, 5, 7]) {
    const fr = f0 * k * (1 + 0.012 * (k - 1));
    const q = 12 / Math.sqrt(k);
    const r = r0 * (1 + 0.35 * (k - 1));
    const x = r * q * (f / fr - fr / f);
    const z = { r, x };
    if (!best || Math.abs(Math.log(f / fr)) < Math.abs(Math.log(best.f / best.fr))) best = { ...z, f, fr };
  }
  void w;
  return { r: best.r, x: best.x };
}

function zToGamma(r, x, z0 = 50) {
  const nr = r - z0, ni = x, dr = r + z0, di = x;
  const d = dr * dr + di * di;
  return [(nr * dr + ni * di) / d, (ni * dr - nr * di) / d];
}

function coax(g, f, lenM = 6, vf = 0.66, dbPer100mAt10MHz = 1.5) {
  // round trip phase and loss
  const beta = 2 * Math.PI * f / (299792458 * vf);
  const ph = -2 * beta * lenM;
  const lossDb = 2 * lenM / 100 * dbPer100mAt10MHz * Math.sqrt(f / 10e6);
  const a = Math.pow(10, -lossDb / 20);
  const c = Math.cos(ph) * a, s = Math.sin(ph) * a;
  return [g[0] * c - g[1] * s, g[0] * s + g[1] * c];
}

function freqList(start, stop, points) {
  const out = [];
  const step = points - 1, span = stop - start;
  const delta = Math.floor(span / step), error = span % step;
  for (let i = 0; i < points; i++) out.push(start + delta * i + Math.floor((Math.floor(step / 2) + error * i) / step));
  return out;
}

export class MockDevice {
  constructor({ antenna = {}, pointDelayMs = 2, chunk = 64, noise = 0.002, emit } = {}) {
    this.antenna = { f0: 14.12e6, r0: 62, coaxM: 6, ...antenna };
    this.pointDelayMs = pointDelayMs;
    this.chunk = chunk;
    this.noise = noise;
    this.emit = emit || (() => {});
    this.line = '';
    this.queue = Promise.resolve();
    this.port = 'antenna'; // what is on the port: antenna | open | short | load
    this.sweep = { start: 50000, stop: 900000000, points: 101 };
    this.calStatus = 0x1e7; // load open short Es Er Et cal'ed
    this.calRange = { lo: 1500000, hi: 31000000 };
    this.collected = new Set();
    this.slots = [
      { lo: 1500000, hi: 31000000, points: 201, status: 0x1e7 },
      { lo: 45000000, hi: 475000000, points: 201, status: 0x1e7 },
      null, null, null, null, null,
    ];
    this.paused = false;
    this.vbat = 4012;
  }

  calibratedFor(f) { return (this.calStatus & 0x100) && f >= this.calRange.lo && f <= this.calRange.hi; }

  // One S11 point: the antenna, or a standard while calibrating
  measure(f) {
    let g;
    if (this.port === 'open') g = [1, 0];
    else if (this.port === 'short') g = [-1, 0];
    else if (this.port === 'load') g = [0, 0];
    else if (this.port === 'cable') g = coax([1, 0], f, 10.4, 0.66, 4.5); // 10.4 m of RG-58, far end open
    else {
      const z = dipoleZ(f, this.antenna);
      g = coax(zToGamma(z.r, z.x), f, this.antenna.coaxM);
    }
    if (!this.calibratedFor(f)) {
      // raw port: some directivity error and tracking error
      const t = f / 1e9;
      g = [g[0] * (0.92 - 0.1 * t) + 0.04, g[1] * (0.92 - 0.1 * t) + 0.03 * Math.sin(t * 9)];
    }
    const n = this.noise;
    return [g[0] + (Math.random() - 0.5) * n, g[1] + (Math.random() - 0.5) * n];
  }

  // Bytes from the PC
  write(bytes) {
    for (const c of bytes) {
      if (c === 0x0d) {
        const line = this.line; this.line = '';
        this.queue = this.queue.then(() => this.exec(line));
      } else if (c === 0x08 || c === 0x7f) {
        if (this.line.length) { this.line = this.line.slice(0, -1); this.out([0x08, 0x20, 0x08]); }
      } else if (c >= 0x20) {
        this.line += String.fromCharCode(c);
        this.out([c]);
      }
    }
  }

  out(data) {
    const b = typeof data === 'string' ? enc.encode(data) : data instanceof Uint8Array ? data : Uint8Array.from(data);
    try {
      for (let i = 0; i < b.length; i += this.chunk) this.emit(b.slice(i, i + this.chunk));
    } catch { /* the link is gone: drop the bytes, as a real unit would */ }
  }

  async exec(line) {
    this.out(NL);
    const args = line.trim().split(/\s+/).filter(Boolean);
    if (args.length) {
      const name = args.shift();
      const fn = this['cmd_' + name];
      if (fn) await fn.call(this, args);
      else this.out(`${name}?${NL}`);
    }
    this.out('ch> ');
  }

  wait(ms) { return new Promise((r) => setTimeout(r, ms)); }

  cmd_info() { this.out(MOCK_INFO.join(NL) + NL); }
  cmd_version() { this.out('1.2.52' + NL); }
  cmd_vbat() { this.out(`${this.vbat} mV${NL}`); }
  cmd_help() { this.out('Commands: scan scan_bin data frequencies freq sweep power bandwidth time sd_list sd_read sd_delete saveconfig clearconfig dump vbat_offset pause resume msg cal save recall trace marker edelay capture measure refresh touch release vbat tcxo reset smooth config usart_cfg usart transform threshold help info version color' + NL); }
  cmd_pause() { this.paused = true; }
  cmd_resume() { this.paused = false; }

  cmd_sweep(a) {
    if (!a.length) { this.out(`${this.sweep.start} ${this.sweep.stop} ${this.sweep.points}${NL}`); return; }
    const [s, e, p] = a.map(Number);
    if (s) this.sweep.start = s;
    if (e) this.sweep.stop = e;
    if (p) this.sweep.points = Math.min(201, p);
  }

  cmd_cal(a) {
    const items = ['load', 'open', 'short', 'thru', 'isoln', 'Es', 'Er', 'Et', "cal'ed"];
    if (!a.length) {
      let s = '';
      for (let i = 0; i < 9; i++) if (this.calStatus & (1 << i)) s += items[i] + ' ';
      this.out(s + NL);
      return;
    }
    const w = a[0];
    if (w === 'reset') { this.calStatus = 0; this.collected.clear(); return; }
    if (w === 'on') { this.calStatus |= 0x100; return; }
    if (w === 'off') { this.calStatus &= ~0x100; return; }
    if (['load', 'open', 'short'].includes(w)) {
      return this.wait(this.sweep.points * this.pointDelayMs).then(() => {
        // Only "collect" when the right standard is fitted, as a real cal would be wrong otherwise
        this.collected.add(w + (this.port === w ? '' : ':wrong'));
        this.calStatus |= 1 << items.indexOf(w);
      });
    }
    if (w === 'done') {
      this.calStatus |= 0x1e0;
      this.calRange = { lo: this.sweep.start, hi: this.sweep.stop };
      return;
    }
    this.out(`usage: cal [load|open|short|thru|isoln|done|on|off|reset]${NL}`);
  }

  cmd_save(a) {
    const id = +a[0];
    if (!(id >= 0 && id < 7)) { this.out(`usage: save 0..6${NL}`); return; }
    this.slots[id] = { lo: this.calRange.lo, hi: this.calRange.hi, points: this.sweep.points, status: this.calStatus };
  }

  cmd_recall(a) {
    const id = +a[0];
    if (!(id >= 0 && id < 7)) { this.out(`usage: recall 0..6${NL}`); return; }
    const s = this.slots[id];
    // As the firmware: an empty slot prints this and leaves the loaded calibration as it was
    if (!s) { this.out('Err, default load' + NL); return; }
    this.sweep = { start: s.lo, stop: s.hi, points: s.points };
    this.calRange = { lo: s.lo, hi: s.hi };
    this.calStatus = s.status;
  }

  async doScan(a, binary) {
    if (a.length < 2 || a.length > 4) { this.out(`usage: scan {start(Hz)} {stop(Hz)} [points] [outmask]${NL}`); return; }
    const start = +a[0], stop = +a[1];
    if (!start || !stop || start > stop) { this.out('frequency range is invalid' + NL); return; }
    let points = this.sweep.points;
    if (a.length >= 3) {
      points = +a[2];
      if (!points || points > 201) { this.out('sweep points exceeds range 201' + NL); return; }
    }
    let mask = a.length === 4 ? +a[3] : 0;
    if (binary) mask |= 0x80;
    this.sweep = { start, stop, points };
    const freqs = freqList(start, stop, points);
    const data = [];
    for (let i = 0; i < points; i++) {
      data.push(this.measure(freqs[i]));
      if (i % 20 === 19) await this.wait(this.pointDelayMs * 20);
    }
    this.paused = true;
    if (!mask) return;
    if (mask & 0x80) {
      const per = (mask & 1 ? 4 : 0) + (mask & 2 ? 8 : 0) + (mask & 4 ? 8 : 0);
      const buf = new ArrayBuffer(4 + points * per);
      const dv = new DataView(buf);
      dv.setUint16(0, mask, true); dv.setUint16(2, points, true);
      let o = 4;
      for (let i = 0; i < points; i++) {
        if (mask & 1) { dv.setUint32(o, freqs[i], true); o += 4; }
        if (mask & 2) { dv.setFloat32(o, data[i][0], true); dv.setFloat32(o + 4, data[i][1], true); o += 8; }
        if (mask & 4) { dv.setFloat32(o, 0, true); dv.setFloat32(o + 4, 0, true); o += 8; }
      }
      this.out(new Uint8Array(buf));
    } else {
      let s = '';
      for (let i = 0; i < points; i++) {
        if (mask & 1) s += freqs[i] + ' ';
        if (mask & 2) s += `${data[i][0].toFixed(9)} ${data[i][1].toFixed(9)} `;
        if (mask & 4) s += '0.000000000 0.000000000 ';
        s += NL;
      }
      this.out(s);
    }
  }
  cmd_scan(a) { return this.doScan(a, false); }
  cmd_scan_bin(a) { return this.doScan(a, true); }

  cmd_frequencies() {
    this.out(freqList(this.sweep.start, this.sweep.stop, this.sweep.points).join(NL) + NL);
  }

  // A 480x320 landscape read of a portrait screen: yellow bar, black page, a curve
  cmd_capture() {
    const W = 480, H = 320;
    const b = new Uint8Array(W * H * 2);
    const put = (x, y, r, g, bl) => {
      const p = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (bl >> 3);
      const i = (y * W + x) * 2; b[i] = p >> 8; b[i + 1] = p & 0xff;
    };
    // portrait (320 wide x 480 tall) drawn, then stored turned: px,py -> x = py, y = 319 - px
    for (let py = 0; py < 480; py++) for (let px = 0; px < 320; px++) {
      let c = [0, 0, 0];
      if (py < 24) c = px < 40 ? [255, 208, 0] : [26, 26, 26];
      else if (px < 6 && py < 120) c = [255, 208, 0];
      else if (py > 440) c = px % 80 < 76 ? [26, 26, 26] : [0, 0, 0];
      const cy = 330 + Math.round(60 * Math.cos((px - 160) / 70));
      if (Math.abs(py - cy) < 2 && py > 250 && py < 430) c = [255, 208, 0];
      put(py, 319 - px, ...c);
    }
    return this.wait(50).then(() => this.out(b));
  }

  cmd_resume_all() {}
}

// A transport (same shape as the Web Serial one) wired to a MockDevice
export class MockTransport {
  constructor(opts = {}) {
    this.listeners = [];
    this.closeListeners = [];
    this.device = new MockDevice({ ...opts, emit: (b) => setTimeout(() => this.listeners.forEach((l) => l(b)), 0) });
    this.label = 'Simulated NanoVNA-H4';
  }
  async open() {}
  async write(bytes) { this.device.write(bytes); }
  onData(cb) { this.listeners.push(cb); }
  onClose(cb) { this.closeListeners.push(cb); }
  async close() { this.closeListeners.forEach((l) => l()); }
}
