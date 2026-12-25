// The NanoVNA-D / DipStick USB shell, as the firmware runs it (main.c):
//  - a command is typed as text and ends with "\r"
//  - the unit echoes what it reads, then "\r\n" when it reads the "\r"
//  - it prints the command's output, then the prompt "ch> "
//  - binary commands (scan_bin, capture, sd_read) write raw bytes before the prompt
// One command runs at a time; this class queues them.

const PROMPT = [0x63, 0x68, 0x3e, 0x20]; // "ch> "
const enc = new TextEncoder();
const dec = new TextDecoder();

function indexOfSeq(buf, len, seq, from = 0) {
  outer: for (let i = from; i <= len - seq.length; i++) {
    for (let j = 0; j < seq.length; j++) if (buf[i + j] !== seq[j]) continue outer;
    return i;
  }
  return -1;
}

export class ShellError extends Error {}
export class TimeoutError extends ShellError {}

export class Shell {
  constructor(transport, { log } = {}) {
    this.t = transport;
    this.buf = new Uint8Array(1 << 16);
    this.len = 0;
    this.op = null;
    this.chain = Promise.resolve();
    this.log = log || (() => {});
    this.closed = false;
    this.t.onData((chunk) => this._onData(chunk));
    if (this.t.onClose) this.t.onClose(() => this._onClose());
  }

  _onData(chunk) {
    if (this.len + chunk.length > this.buf.length) {
      let size = this.buf.length;
      while (size < this.len + chunk.length) size *= 2;
      const nb = new Uint8Array(size);
      nb.set(this.buf.subarray(0, this.len));
      this.buf = nb;
    }
    this.buf.set(chunk, this.len);
    this.len += chunk.length;
    this._pump();
  }

  _onClose() {
    this.closed = true;
    if (this.op) { const op = this.op; this.op = null; clearTimeout(op.timer); op.reject(new ShellError('The NanoVNA was disconnected')); }
  }

  _consume(n) {
    this.buf.copyWithin(0, n, this.len);
    this.len -= n;
  }

  _pump() {
    const op = this.op;
    if (!op) return;
    let r;
    try { r = op.check(); } catch (e) { this.op = null; clearTimeout(op.timer); op.reject(e); return; }
    if (r !== undefined) { this.op = null; clearTimeout(op.timer); op.resolve(r); }
  }

  _run(write, check, timeout) {
    const task = async () => {
      if (this.stale && !this.closed) await this._resync();
      return this._start(write, check, timeout);
    };
    const p = this.chain.then(task, task);
    this.chain = p.catch(() => {});
    return p;
  }

  // After a timeout the late reply may still arrive: wait for it to end, then get a fresh prompt
  async _resync() {
    this.stale = false;
    const quiet = async () => { let n; do { n = this.len; await new Promise((r) => setTimeout(r, 250)); } while (this.len !== n); };
    await quiet();
    this.len = 0;
    await this.t.write(enc.encode('\r'));
    const until = Date.now() + 1500;
    while (Date.now() < until && !(this.len >= 4 && indexOfSeq(this.buf, this.len, PROMPT, this.len - 4) === this.len - 4)) {
      await new Promise((r) => setTimeout(r, 30));
    }
    await quiet();
    this.len = 0;
  }

  _start(write, check, timeout) {
    return new Promise((resolve, reject) => {
      if (this.closed) { reject(new ShellError('Not connected')); return; }
      const op = { check, resolve, reject };
      op.timer = setTimeout(() => {
        if (this.op === op) { this.op = null; this.stale = true; reject(new TimeoutError('The NanoVNA did not answer in time')); }
      }, timeout);
      this.op = op;
      Promise.resolve(write()).then(() => this._pump(), (e) => { this.op = null; clearTimeout(op.timer); reject(e); });
    });
  }

  // Get to a clean prompt: send "\r" and wait for "ch> " with nothing after it.
  async sync(tries = 4) {
    for (let i = 0; i < tries; i++) {
      try {
        await this._run(async () => { this.len = 0; await this.t.write(enc.encode('\r')); }, () => {
          const at = indexOfSeq(this.buf, this.len, PROMPT);
          if (at < 0) return undefined;
          // wait a moment for stray output, then take everything up to the last prompt
          const last = this.len >= 4 && indexOfSeq(this.buf, this.len, PROMPT, this.len - 4) === this.len - 4;
          if (!last) return undefined;
          this.len = 0;
          return true;
        }, 800);
        return true;
      } catch (e) {
        if (!(e instanceof TimeoutError)) throw e;
      }
    }
    throw new TimeoutError('No "ch>" prompt. Is this a NanoVNA, switched on and not in update mode?');
  }

  // Skip the echoed command line. Returns the offset after its "\r\n", or -1.
  _afterEcho() {
    for (let i = 0; i < this.len - 1; i++) if (this.buf[i] === 0x0d && this.buf[i + 1] === 0x0a) return i + 2;
    return -1;
  }

  // Run a text command; resolves with its output (no echo, no prompt), lines joined by "\n".
  cmd(line, { timeout = 3000 } = {}) {
    this.log('>', line);
    return this._run(() => this.t.write(enc.encode(line + '\r')), () => {
      const start = this._afterEcho();
      if (start < 0) return undefined;
      const at = indexOfSeq(this.buf, this.len, PROMPT, start);
      if (at < 0) return undefined;
      const text = dec.decode(this.buf.subarray(start, at)).replace(/\r\n/g, '\n').replace(/\n$/, '');
      this._consume(at + PROMPT.length);
      this.log('<', text);
      return text;
    }, timeout);
  }

  // Run a binary command. size(bytes) gets the bytes after the echo so far and
  // returns the full payload length, or null until it can tell.
  binary(line, size, { timeout = 10000 } = {}) {
    this.log('>', line);
    return this._run(() => this.t.write(enc.encode(line + '\r')), () => {
      const start = this._afterEcho();
      if (start < 0) return undefined;
      const avail = this.buf.subarray(start, this.len);
      const need = size(avail);
      if (need == null || avail.length < need + PROMPT.length) {
        // A text error ends with the prompt long before the payload would
        if ((need == null || avail.length < need) && avail.length <= 72) {
          // only the first bytes can hold a text error ending in the prompt
          const at = indexOfSeq(this.buf, this.len, PROMPT, start);
          if (at >= 0 && at < start + 64) {
            const head = dec.decode(this.buf.subarray(start, at));
            if (/usage|invalid|exceeds|err|\?/.test(head)) {
              this._consume(at + PROMPT.length);
              throw new ShellError(head.trim());
            }
          }
        }
        return undefined;
      }
      const data = this.buf.slice(start, start + need);
      if (indexOfSeq(this.buf, start + need + PROMPT.length, PROMPT, start + need) !== start + need) {
        this._consume(this.len);
        throw new ShellError('Unexpected data after ' + line.split(' ')[0]);
      }
      this._consume(start + need + PROMPT.length);
      this.log('<', `[${need} bytes]`);
      return data;
    }, timeout);
  }

  async close() {
    this.closed = true;
    await this.t.close();
  }
}
