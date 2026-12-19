// The Web Serial transport, driven through a fake SerialPort whose streams talk to the simulated unit.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { MockDevice } from '../src/lib/mock-device.js';
import { WebSerialTransport } from '../src/lib/transport-webserial.js';
import { NanoVNA } from '../src/lib/vna.js';

function fakePort() {
  let ctrl;
  const dev = new MockDevice({ pointDelayMs: 0, chunk: 61, emit: (b) => ctrl.enqueue(b) });
  const port = {
    opened: false,
    getInfo: () => ({ usbVendorId: 0x0483, usbProductId: 0x5740 }),
    async open(o) { assert.equal(o.baudRate, 115200); this.opened = true;
      this.readable = new ReadableStream({ start(c) { ctrl = c; } });
      this.writable = new WritableStream({ write(chunk) { dev.write(chunk); } }); },
    async close() { this.opened = false; },
  };
  return { port, dev, end: () => ctrl.close() };
}

globalThis.navigator ??= {};
navigator.serial = new EventTarget();

test('web serial transport runs commands and scans', async () => {
  const { port } = fakePort();
  const t = new WebSerialTransport(port);
  assert.equal(t.label, 'NanoVNA (USB)');
  await t.open();
  const v = new NanoVNA(t);
  const info = await v.connect();
  assert.equal(info.dipstick, 'DT-1.17');
  const d = await v.scan(7e6, 7.3e6, 51);
  assert.equal(d.freqs.length, 51);
  await v.close();
  assert.equal(port.opened, false);
});

test('unplugging rejects the pending command', async () => {
  const { port, end } = fakePort();
  const t = new WebSerialTransport(port);
  await t.open();
  const v = new NanoVNA(t);
  await v.connect();
  let closed = false;
  t.onClose(() => { closed = true; });
  const p = v.scan(1e6, 30e6, 201);
  end();
  await assert.rejects(p, /disconnected/);
  assert.ok(closed);
});
