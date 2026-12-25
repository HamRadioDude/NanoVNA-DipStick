import { test } from 'node:test';
import assert from 'node:assert/strict';
import { MockTransport } from '../src/lib/mock-device.js';
import { NanoVNA, parseInfo, captureToImageData } from '../src/lib/vna.js';
import { analyze } from '../src/lib/rf.js';
import { bandSweep, bandEdges, modeTarget, BANDS } from '../src/lib/bands.js';

function make(opts) { return new NanoVNA(new MockTransport({ pointDelayMs: 0, ...opts })); }

test('connects and reads DipStick info', async () => {
  const v = make();
  const info = await v.connect();
  assert.equal(info.board, 'NanoVNA-H 4');
  assert.equal(info.dipstick, 'DT-1.17');
  assert.equal(info.base, '1.2.52');
  assert.equal(info.points, 201);
  assert.deepEqual(info.lcd, { w: 480, h: 320 });
  assert.equal(info.version, '1.2.52');
  assert.equal(await v.battery(), 4012);
});

test('binary scan decodes frequencies and S11', async () => {
  const v = make({ chunk: 7 });
  await v.connect();
  const { freqs, s11 } = await v.scan(14000000, 14350000, 11);
  assert.equal(freqs.length, 11);
  assert.equal(freqs[0], 14000000);
  assert.equal(freqs[10], 14350000);
  assert.equal(s11.length, 11);
  assert.ok(s11.every(([r, i]) => Math.hypot(r, i) < 1.01));
});

test('text scan fallback gives the same shape', async () => {
  const v = make();
  await v.connect();
  v.binaryScan = false;
  const { freqs, s11 } = await v.scan(7000000, 7300000, 21);
  assert.equal(freqs.length, 21); assert.equal(s11.length, 21);
});

test('unknown command answers name?', async () => {
  const v = make();
  await v.connect();
  assert.equal(await v.raw('bogus'), 'bogus?');
});

test('commands queue in order', async () => {
  const v = make();
  await v.connect();
  const [a, b, c] = await Promise.all([v.raw('version'), v.battery(), v.scan(1e6, 2e6, 5)]);
  assert.equal(a, '1.2.52'); assert.equal(b, 4012); assert.equal(c.freqs.length, 5);
});

test('invalid scan range raises a readable error', async () => {
  const v = make();
  await v.connect();
  await assert.rejects(() => v.shell.binary('scan_bin 20 10 11 3', () => null), /frequency range is invalid/);
  assert.equal(await v.raw('version'), '1.2.52'); // still in step
});

test('slots list and calibration flow', async () => {
  const v = make();
  await v.connect();
  const slots = await v.listSlots();
  assert.equal(slots.length, 7);
  assert.equal(slots[0].empty, false); assert.equal(slots[0].lo, 1500000);
  assert.equal(slots[2].empty, true);
  await v.setSweep(14e6, 14.35e6, 101);
  await v.calReset();
  assert.equal((await v.calStatus()).applied, false);
  for (const s of ['open', 'short', 'load']) await v.calCollect(s);
  await v.calDone();
  await v.saveSlot(3);
  const st = await v.calStatus();
  assert.ok(st.applied && st.open && st.short && st.load);
  assert.equal((await v.listSlots())[3].lo, 14000000);
});

test('capture returns a full frame', async () => {
  const v = make();
  await v.connect();
  const cap = await v.capture();
  assert.equal(cap.data.length, 480 * 320 * 2);
  const img = captureToImageData(cap, 1);
  assert.equal(img.width, 320); assert.equal(img.height, 480);
  // top-left of the upright portrait is the yellow DT badge
  const [r, g, b] = img.data; assert.ok(r > 240 && g > 195 && g < 215 && b < 10, `${r},${g},${b}`);
});

test('analysis finds the simulated 20m dip', async () => {
  const v = make({ noise: 0 });
  await v.connect();
  const { start, stop } = bandSweep(5);
  const { freqs, s11 } = await v.scan(start, stop, 101);
  const a = analyze(freqs, s11, modeTarget(5, 0));
  assert.ok(a.fDip > 14.0e6 && a.fDip < 14.3e6, 'dip ' + a.fDip);
  assert.ok(a.swr < 1.6, 'swr ' + a.swr);
  assert.ok(a.bwValid);
  assert.ok(a.trim);
});

test('band data matches firmware', () => {
  assert.equal(BANDS.length, 26);
  assert.deepEqual(bandEdges(3, 1), { lo: 7000000, hi: 7200000 });
  assert.equal(modeTarget(5, 2, 2), 14082500);
  assert.equal(modeTarget(19, 0), 127500000);
  assert.deepEqual(bandSweep(5), { start: 13825000, stop: 14525000 });
});

test('parseInfo copes with Lite', () => {
  const i = parseInfo('Board: NanoVNA-H\nDude Tested edition: DipStick Lite 0.16\r\nVersion: 1.2.52 [p:101, IF:12k, ADC:192k, Lcd:320x240]');
  assert.equal(i.dipstick, 'Lite 0.16'); assert.equal(i.points, 101);
});

test('a late reply after a timeout does not shift later replies', async () => {
  const v = make();
  await v.connect();
  const dev = v.shell.t.device;
  const orig = dev.cmd_version;
  dev.cmd_version = function () { return this.wait(400).then(() => orig.call(this)); };
  await assert.rejects(() => v.shell.cmd('version', { timeout: 100 }), /did not answer/);
  dev.cmd_version = orig;
  assert.equal(await v.battery(), 4012);
  assert.equal(await v.raw('version'), '1.2.52');
});

test('calibration steps fail loudly when the unit refuses', async () => {
  const v = make();
  await v.connect();
  const dev = v.shell.t.device;
  dev.cmd_save = function () { this.out('usage: save 0..6\r\n'); };
  await assert.rejects(() => v.saveSlot(9), /refused/);
});
