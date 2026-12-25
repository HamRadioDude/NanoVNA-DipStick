// What the app asks of the NanoVNA, in the firmware's own commands (main.c).
import { Shell, ShellError } from './shell.js';
import { MAX_POINTS, SLOT_COUNT } from './bands.js';

const CAL_ITEMS = ['load', 'open', 'short', 'thru', 'isoln', 'Es', 'Er', 'Et', "cal'ed"];

export function parseInfo(text) {
  const lines = text.split('\n');
  const info = { raw: text, board: '', dipstick: '', base: '', points: MAX_POINTS, lcd: { w: 480, h: 320 } };
  for (const l of lines) {
    let m;
    if ((m = l.match(/^Board:\s*(.+)$/))) info.board = m[1].trim();
    if ((m = l.match(/DipStick\s+(Lite [0-9.]+[-\w]*)/))) info.dipstick = m[1];
    if ((m = l.match(/Dude Tested edition\s+(DT-[0-9.]+)/))) info.dipstick = m[1];
    if ((m = l.match(/^Version:\s*(\S+)\s*\[(.*)\]/))) {
      info.base = m[1];
      const p = m[2].match(/p:(\d+)/); if (p) info.points = +p[1];
      const lcd = m[2].match(/Lcd:(\d+)x(\d+)/); if (lcd) info.lcd = { w: +lcd[1], h: +lcd[2] };
    }
  }
  return info;
}

export function parseCalStatus(text) {
  const words = text.trim().split(/\s+/).filter(Boolean);
  const set = new Set(words.filter((w) => CAL_ITEMS.includes(w)));
  return { items: [...set], applied: set.has("cal'ed"), open: set.has('open'), short: set.has('short'), load: set.has('load') };
}

export class NanoVNA {
  constructor(transport, opts = {}) {
    this.shell = new Shell(transport, opts);
    this.info = null;
    this.binaryScan = true;
  }

  async connect() {
    await this.shell.sync();
    this.info = parseInfo(await this.shell.cmd('info'));
    this.info.version = (await this.shell.cmd('version')).trim();
    return this.info;
  }

  get isDipStick() { return !!(this.info && this.info.dipstick); }

  async battery() {
    const t = await this.shell.cmd('vbat');
    const m = t.match(/(-?\d+)\s*mV/);
    return m ? +m[1] : null;
  }

  // One sweep. Returns { freqs, s11 } with s11 as [re, im] pairs.
  async scan(start, stop, points = 101) {
    start = Math.round(start); stop = Math.round(stop);
    points = Math.max(2, Math.min(this.info?.points || MAX_POINTS, Math.round(points)));
    if (!(start > 0 && stop >= start)) throw new ShellError('Frequency range is invalid');
    const timeout = 4000 + points * 120;
    if (this.binaryScan) {
      try {
        const data = await this.shell.binary(`scan_bin ${start} ${stop} ${points} 3`, (b) => {
          if (b.length < 4) return null;
          const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
          const mask = dv.getUint16(0, true), n = dv.getUint16(2, true);
          const per = (mask & 1 ? 4 : 0) + (mask & 2 ? 8 : 0) + (mask & 4 ? 8 : 0);
          return 4 + n * per;
        }, { timeout });
        return decodeScanBin(data);
      } catch (e) {
        if (!(e instanceof ShellError) || !/scan_bin\?/.test(e.message)) throw e;
        this.binaryScan = false; // firmware without scan_bin: fall back to text
      }
    }
    const text = await this.shell.cmd(`scan ${start} ${stop} ${points} 3`, { timeout });
    return decodeScanText(text);
  }

  async calStatus() { return parseCalStatus(await this.shell.cmd('cal')); }

  // Sweep range the unit holds now
  async sweepRange() {
    const t = (await this.shell.cmd('sweep')).trim().split(/\s+/).map(Number);
    return { start: t[0], stop: t[1], points: t[2] };
  }

  // Commands that print nothing when they work: any text back is the unit saying no
  async quiet(line, opts) {
    const t = await this.shell.cmd(line, opts);
    if (t.trim()) throw new ShellError(`The unit refused "${line}": ${t.trim()}`);
  }

  async setSweep(start, stop, points) {
    points = Math.min(points, this.info?.points || MAX_POINTS);
    await this.quiet(`sweep ${Math.round(start)} ${Math.round(stop)} ${points}`);
    const r = await this.sweepRange();
    if (r.start !== Math.round(start) || r.stop !== Math.round(stop)) throw new ShellError('The unit did not take the new sweep range');
    return points;
  }

  async recall(slot) {
    const t = await this.shell.cmd(`recall ${slot}`, { timeout: 5000 });
    return !/Err/.test(t);
  }

  // Look at every calibration slot: recall each, read its range and status.
  // Leaves the unit on whichever slot is recalled last; callers recall the one they want after.
  async listSlots() {
    const slots = [];
    for (let id = 0; id < SLOT_COUNT; id++) {
      const ok = await this.recall(id);
      if (!ok) { slots.push({ id, empty: true }); continue; }
      const st = await this.calStatus();
      const r = await this.sweepRange();
      slots.push({ id, empty: !st.applied, lo: r.start, hi: r.stop, points: r.points, status: st });
    }
    return slots;
  }

  // Calibration steps, one standard at a time (cal open / short / load)
  async calReset() { await this.quiet('cal reset'); }
  async calCollect(std) {
    if (!['open', 'short', 'load'].includes(std)) throw new Error('Unknown standard ' + std);
    await this.quiet(`cal ${std}`, { timeout: 30000 });
    const st = await this.calStatus();
    if (!st[std]) throw new ShellError(`The unit did not record the ${std} measurement`);
  }
  async calDone() {
    await this.quiet('cal done', { timeout: 10000 });
    if (!(await this.calStatus()).applied) throw new ShellError('The unit did not finish the calibration');
  }
  async saveSlot(slot) { await this.quiet(`save ${slot}`, { timeout: 10000 }); }

  // Screenshot: raw RGB565, big-endian, LCD_WIDTH x LCD_HEIGHT. DipStick reads the panel
  // in landscape, so a portrait screen comes out turned a quarter turn (main.c cmd_capture).
  async capture() {
    const { w, h } = this.info?.lcd || { w: 480, h: 320 };
    const data = await this.shell.binary('capture', () => w * h * 2, { timeout: 15000 });
    return { w, h, data };
  }

  async raw(line) { return this.shell.cmd(line, { timeout: 15000 }); }

  // Hand the unit back to its own screens
  async release() {
    try { await this.shell.cmd('resume', { timeout: 1500 }); } catch { /* unplugged */ }
  }

  async close() {
    await this.release();
    await this.shell.close();
  }
}

export function decodeScanBin(data) {
  const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
  const mask = dv.getUint16(0, true), n = dv.getUint16(2, true);
  const freqs = [], s11 = [];
  let o = 4;
  for (let i = 0; i < n; i++) {
    if (mask & 1) { freqs.push(dv.getUint32(o, true)); o += 4; }
    if (mask & 2) { s11.push([dv.getFloat32(o, true), dv.getFloat32(o + 4, true)]); o += 8; }
    if (mask & 4) o += 8;
  }
  return { freqs, s11 };
}

export function decodeScanText(text) {
  const freqs = [], s11 = [];
  for (const line of text.split('\n')) {
    const v = line.trim().split(/\s+/).map(Number);
    if (v.length >= 3 && v.every((x) => isFinite(x))) { freqs.push(v[0]); s11.push([v[1], v[2]]); }
  }
  return { freqs, s11 };
}

// RGB565 big-endian to RGBA, turned upright if asked (quarter turns clockwise)
export function captureToImageData(cap, turns = 0) {
  const { w, h, data } = cap;
  const W = turns % 2 ? h : w, H = turns % 2 ? w : h;
  const out = new Uint8ClampedArray(W * H * 4);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const i = (y * w + x) * 2;
      const p = (data[i] << 8) | data[i + 1];
      let X = x, Y = y;
      if (turns === 1) { X = h - 1 - y; Y = x; }
      else if (turns === 2) { X = w - 1 - x; Y = h - 1 - y; }
      else if (turns === 3) { X = y; Y = w - 1 - x; }
      const o = (Y * W + X) * 4;
      out[o] = ((p >> 11) & 31) * 255 / 31;
      out[o + 1] = ((p >> 5) & 63) * 255 / 63;
      out[o + 2] = (p & 31) * 255 / 31;
      out[o + 3] = 255;
    }
  }
  return { width: W, height: H, data: out };
}
