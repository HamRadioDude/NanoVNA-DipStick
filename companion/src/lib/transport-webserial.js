// Web Serial transport: works in the Electron app (Chromium) and in Chrome/Edge.
export const NANOVNA_USB = { usbVendorId: 0x0483, usbProductId: 0x5740 }; // STM32 virtual COM port

export class WebSerialTransport {
  static supported() { return typeof navigator !== 'undefined' && 'serial' in navigator; }

  // Ask the person to pick a port (Electron shows our own picker, see electron/main.cjs)
  static async request() { return new WebSerialTransport(await navigator.serial.requestPort()); }

  // Ports already allowed earlier, NanoVNA first
  static async known() {
    const ports = await navigator.serial.getPorts();
    return ports.sort((a, b) => isNano(b) - isNano(a));
  }

  constructor(port) {
    this.port = port;
    this.listeners = [];
    this.closeListeners = [];
    this.reader = null;
    this.closing = false;
    const info = port.getInfo ? port.getInfo() : {};
    this.label = isNano(port) ? 'NanoVNA (USB)' : `USB serial ${hex(info.usbVendorId)}:${hex(info.usbProductId)}`;
  }

  async open() {
    // USB CDC ignores the baud rate; 115200 is what PC programs use
    await this.port.open({ baudRate: 115200, bufferSize: 1 << 16 });
    this.writer = this.port.writable.getWriter();
    this._readLoop();
    this._onDisconnect = (e) => { if (e.target === this.port) this._closed(); };
    navigator.serial.addEventListener('disconnect', this._onDisconnect);
  }

  async _readLoop() {
    // A non-fatal read error (a framing glitch) gives a fresh port.readable: keep reading.
    // The stream ending, or readable going null, means the port closed or was unplugged.
    let ended = false;
    while (this.port.readable && !this.closing && !ended) {
      this.reader = this.port.readable.getReader();
      try {
        for (;;) {
          const { value, done } = await this.reader.read();
          if (done) { ended = true; break; }
          if (value && value.length) this.listeners.forEach((l) => l(value));
        }
      } catch {
        // fatal errors leave port.readable null, which ends the loop
      } finally {
        try { this.reader.releaseLock(); } catch { /* already released */ }
      }
    }
    this._closed();
  }

  _closed() {
    if (this._didClose) return;
    this._didClose = true;
    navigator.serial.removeEventListener('disconnect', this._onDisconnect);
    this.closeListeners.forEach((l) => l());
  }

  async write(bytes) { await this.writer.write(bytes); }
  onData(cb) { this.listeners.push(cb); }
  onClose(cb) { this.closeListeners.push(cb); }

  async close() {
    this.closing = true;
    try { await this.reader?.cancel(); } catch { /* ignore */ }
    try { this.writer?.releaseLock(); } catch { /* ignore */ }
    try { await this.port.close(); } catch { /* ignore */ }
    this._closed();
  }
}

function isNano(port) {
  const i = port.getInfo ? port.getInfo() : {};
  return i.usbVendorId === NANOVNA_USB.usbVendorId && i.usbProductId === NANOVNA_USB.usbProductId ? 1 : 0;
}
function hex(v) { return v == null ? '?' : v.toString(16).padStart(4, '0'); }
