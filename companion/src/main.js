import './styles.css';
import { h, clear } from './ui/dom.js';
import { NanoVNA } from './lib/vna.js';
import { MockTransport } from './lib/mock-device.js';
import { WebSerialTransport } from './lib/transport-webserial.js';
import { BANDS, bandSweep, bandEdges, modeTarget } from './lib/bands.js';
import { SCREENS } from './ui/screens.js';

// ---------------------------------------------------------------- settings
const DEFAULTS = { theme: 'dt', region: 2, points: 101, units: 'm', coax: 0, band: 5, mode: 0, z0: 50 };
const settings = { ...DEFAULTS, ...JSON.parse(localStorage.getItem('dt.settings') || '{}') };
function saveSettings() { localStorage.setItem('dt.settings', JSON.stringify(settings)); }
document.documentElement.dataset.theme = settings.theme;

// ---------------------------------------------------------------- app state
const app = {
  settings, saveSettings,
  vna: null, kind: null, info: null, battery: null,
  slots: null, slot: -1, calOn: false,
  screen: null, screenId: 'check',
  held: false,
  target: null, // typed target (Hz) or null for the band/mode target
};
window.__app = app; // for tests

const root = document.getElementById('app');
const statusEl = h('header.status');
const menuEl = h('nav.menu', { 'aria-label': 'Screens' });
const pageEl = h('main.page');
const keysEl = h('footer.keys');
const CREDIT = 'Developed by Francois Stols 2026';
// eslint-disable-next-line no-undef
const VERSION = typeof __APP_VERSION__ === 'string' ? __APP_VERSION__.replace(/\.0$/, '') : '';
app.version = VERSION;
const creditEl = () => h('div.credit', CREDIT);

// ---------------------------------------------------------------- helpers shared with screens
let toastTimer;
app.toast = (text, warn = false) => {
  document.querySelector('.toast')?.remove();
  const t = h('div.toast', { class: warn ? 'warn' : '', role: 'status' }, text);
  document.body.append(t);
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.remove(), 4200);
};

app.dialog = ({ title, text, options = [], cancel = 'Cancel', confirm }) => new Promise((resolve) => {
  // A key that opened the dialog (Enter in a text box) must not also press its buttons
  const opened = performance.now();
  const close = (v, e) => {
    // e.detail is 0 for a keyboard press, 1+ for a mouse click
    if (e && e.detail === 0 && performance.now() - opened < 400) return;
    scrim.remove(); document.removeEventListener('keydown', onKey); resolve(v);
  };
  const onKey = (e) => { if (e.key === 'Escape') close(null); };
  const opts = options.length ? h('div.opts', options.map((o) => h('button', { on: { click: (e) => close(o.value, e) } },
    h('span', h('div.n', o.label), o.detail && h('div.d', o.detail)), o.tag ? h('span.tagline', o.tag) : ''))) : null;
  const foot = h('div.foot', cancel && h('button.btn', { on: { click: () => close(null) } }, cancel),
    confirm && h('button.btn.primary', { on: { click: (e) => close(true, e) } }, confirm));
  const scrim = h('div.scrim', { on: { click: (e) => { if (e.target === scrim) close(null); } } },
    h('div.dialog', { role: 'dialog', 'aria-modal': 'true', 'aria-label': title }, h('h2', title), text && h('p', text), opts, foot));
  document.body.append(scrim);
  document.addEventListener('keydown', onKey);
  // Confirmations start on Cancel, so a stray Enter never confirms
  (scrim.querySelector('.opts button') || scrim.querySelector('.foot button'))?.focus();
});

app.band = () => BANDS[settings.band];
app.bandEdges = () => bandEdges(settings.band, settings.region);
app.targetHz = () => app.target ?? (modeTarget(settings.band, settings.mode, settings.region) || modeTarget(settings.band, 0, settings.region));
app.bandSweep = () => bandSweep(settings.band, settings.region);

app.setBand = async (index, { keepTarget = false } = {}) => {
  settings.band = (index + BANDS.length) % BANDS.length;
  if (!modeTarget(settings.band, settings.mode, settings.region)) settings.mode = 0;
  if (!keepTarget) app.target = null;
  saveSettings();
  const s = app.bandSweep(), e = app.bandEdges();
  await app.useRange(s.start, s.stop, e.lo, e.hi);
  renderStatus(); renderMenu();
};

// Pick the calibration the unit itself would use for this view (dt_select_band):
// a slot covering the whole view, else one covering the band, else none (NO CAL).
app.useRange = async (start, stop, lo = start, hi = stop) => {
  if (!app.vna || !app.slots) return;
  const fits = (a, b) => app.slots.filter((s) => !s.empty && s.lo <= a && s.hi >= b).sort((x, y) => (x.hi - x.lo) - (y.hi - y.lo));
  const pick = fits(start, stop)[0] || fits(lo, hi)[0];
  try {
    if (pick) {
      if (pick.id !== app.slot || !app.calOn) {
        if (await app.vna.recall(pick.id)) { app.slot = pick.id; app.calOn = true; }
        else { app.slot = -1; app.calOn = false; app.toast(`The unit could not load calibration slot ${pick.id}.`, true); }
      }
    } else {
      // Always: listing the slots leaves the last one recalled, and a calibration for
      // another range would be wrong here (the unit shows NO CAL in this case too)
      await app.vna.raw('cal off');
      app.slot = -1; app.calOn = false;
    }
  } catch (e) { app.toast(e.message, true); }
  renderStatus();
};

app.refreshSlots = async () => {
  app.slots = await app.vna.listSlots();
  app.slot = -1; app.calOn = false;
};

// ---------------------------------------------------------------- sweep loop
let loopGen = 0;
app.requestSweep = () => {
  const gen = ++loopGen;
  (async () => {
    // let any running scan finish; the shell queue keeps them in order
    while (gen === loopGen && app.vna && app.screen?.sweep && !app.held) {
      const cfg = app.screen.sweep();
      if (!cfg) break;
      try {
        const data = await app.vna.scan(cfg.start, cfg.stop, cfg.points);
        if (gen !== loopGen) break;
        app.screen.onSweep?.(data);
      } catch (e) {
        if (!app.vna) break;
        app.toast(e.message, true);
        await new Promise((r) => setTimeout(r, 1500));
      }
      if (cfg.once) break;
      await new Promise((r) => setTimeout(r, cfg.gap ?? 40));
    }
  })();
};
app.stopSweep = () => { loopGen++; };
app.setHeld = (v) => { app.held = v; if (!v) app.requestSweep(); renderKeys(); renderStatus(); };

// ---------------------------------------------------------------- frame
function renderStatus() {
  const s = app.screen;
  const cal = app.vna ? (app.calOn ? h('div.cell.good', 'CAL OK') : h('div.cell.warn', 'NO CAL')) : null;
  clear(statusEl,
    h('div.badge', 'DT'),
    h('div.title', s ? s.title : 'DipStick Companion'),
    h('div.spacer'),
    app.vna && s?.sweep ? (app.held ? h('div.cell.held', 'HELD') : h('div.cell.live', 'LIVE')) : null,
    app.vna && s?.showsBand ? h('div.cell', app.band().name) : null,
    cal,
    app.battery != null ? h('div.cell.num', batteryText(app.battery)) : null,
    h('div.cell', h('span.dot', { class: app.kind === 'demo' ? 'demo' : app.vna ? 'on' : '' }),
      app.vna ? (app.kind === 'demo' ? 'Demo unit' : (app.info?.dipstick || 'NanoVNA')) : 'Not connected'),
  );
}

// H4 battery: about 3.3 V empty to 4.2 V full
function batteryText(mv) {
  const pct = Math.max(0, Math.min(100, Math.round((mv - 3300) / 9)));
  return `${pct}%`;
}

function renderMenu() {
  clear(menuEl, SCREENS.filter((s) => !s.hidden).map((s, i) => [
    s.gap ? h('div.sep') : null,
    h('button', {
      'aria-current': s.id === app.screenId ? 'page' : null,
      disabled: !app.vna,
      on: { click: () => go(s.id) },
      title: `${s.title} (Ctrl+${i + 1})`,
    }, h('span', s.title), h('span.hint', s.hint ? s.hint(app) : '')),
  ]));
}

let keyHandlers = [];
function renderKeys() {
  const keys = (app.screen?.keys?.(app) || []).slice(0, 4);
  while (keys.length < 4) keys.push(null);
  keyHandlers = keys.map((k) => k && !k.disabled ? k.action : null);
  clear(keysEl, keys.map((k, i) => k
    ? h('button', { class: k.primary ? 'primary' : '', disabled: !!k.disabled, on: { click: () => k.action() }, title: `${k.label} (F${i + 1})` },
      k.label, h('kbd', `F${i + 1}`))
    : h('button', { disabled: true, 'aria-hidden': 'true', tabindex: -1 })));
}
app.renderKeys = renderKeys;
app.renderStatus = renderStatus;
app.renderMenu = renderMenu;
// In demo mode, what is fitted to the simulated port (antenna, open, short, load, cable)
app.demoPort = (what) => { if (app.kind === 'demo') app.vna.shell.t.device.port = what; };

document.addEventListener('keydown', (e) => {
  if (document.querySelector('.scrim')) return;
  const m = e.key.match(/^F([1-4])$/);
  if (m) { e.preventDefault(); keyHandlers[+m[1] - 1]?.(); return; }
  if ((e.ctrlKey || e.metaKey) && /^[1-9]$/.test(e.key) && app.vna) {
    const list = SCREENS.filter((s) => !s.hidden);
    const s = list[+e.key - 1];
    if (s) { e.preventDefault(); go(s.id); }
    return;
  }
  if (e.target.matches('input, select, textarea')) return;
  app.screen?.onKey?.(e);
});

async function go(id) {
  app.stopSweep();
  app.screen?.unmount?.();
  const def = SCREENS.find((s) => s.id === id) || SCREENS[0];
  app.screenId = def.id;
  app.held = false;
  app.screen = def.create(app);
  clear(pageEl);
  renderMenu(); renderStatus(); renderKeys();
  await app.screen.mount(pageEl);
  renderKeys();
  if (app.screen.sweep) app.requestSweep();
}
app.go = go;

// ---------------------------------------------------------------- connect
let pickerOpen = false;
if (window.desktop?.isElectron) {
  // Electron hands us the port list for navigator.serial.requestPort()
  window.desktop.onSerialPorts(async (list) => {
    const nano = list.filter((p) => p.vendorId === 0x0483 && p.productId === 0x5740);
    if (nano.length === 1) { window.desktop.choosePort(nano[0].portId); return; }
    if (!list.length) {
      window.desktop.choosePort('');
      return;
    }
    pickerOpen = true;
    const id = await app.dialog({
      title: 'Choose the NanoVNA',
      text: 'Pick the port your NanoVNA is on. On Windows it shows as a COM port.',
      options: list.map((p) => ({
        value: p.portId,
        label: p.portName || p.displayName || 'Serial port',
        detail: p.displayName && p.displayName !== p.portName ? p.displayName : null,
        tag: p.vendorId === 0x0483 && p.productId === 0x5740 ? 'NanoVNA' : null,
      })),
    });
    pickerOpen = false;
    window.desktop.choosePort(id || '');
  });
}
void pickerOpen;

async function connect(kind) {
  let transport;
  if (kind === 'demo') transport = new MockTransport();
  else {
    if (!WebSerialTransport.supported()) throw new Error('This window has no serial port access. Run the desktop app, or use Chrome or Edge.');
    try { transport = await WebSerialTransport.request(); } catch (e) {
      if (e.name === 'NotFoundError') throw new Error('No port was chosen. Plug the NanoVNA in, switch it on, then try again.');
      throw e;
    }
  }
  showStart({ busy: 'Connecting…' });
  try { await transport.open(); } catch (e) {
    throw new Error(`Could not open the port: ${e.message}. Close other programs using it (NanoVNA-Saver, a terminal) and try again.`);
  }
  const vna = new NanoVNA(transport, { log: consoleLog });
  try {
    const info = await vna.connect();
    app.vna = vna; app.kind = kind; app.info = info;
    transport.onClose?.(() => { if (app.vna === vna) lost('The NanoVNA was disconnected.'); });
    showStart({ busy: 'Reading the calibrations on the unit…' });
    await app.refreshSlots();
    app.battery = await vna.battery().catch(() => null);
    batteryTimer = setInterval(async () => { if (app.vna && !app.held) { app.battery = await app.vna.battery().catch(() => app.battery); renderStatus(); } }, 30000);
    if (!info.dipstick) app.toast('This unit does not report DipStick firmware. Most screens still work.', true);
    root.classList.remove('starting');
    root.replaceChildren(statusEl, h('div.body', menuEl, pageEl), keysEl, creditEl());
    await app.setBand(settings.band, { keepTarget: true });
    await go(app.screenId);
  } catch (e) {
    app.vna = null; // first, so closing the port below is not reported as an unplug
    try { await transport.close(); } catch { /* ignore */ }
    throw e;
  }
}

let batteryTimer;
async function disconnect(message) {
  app.stopSweep();
  clearInterval(batteryTimer);
  const vna = app.vna;
  app.vna = null; app.slots = null; app.battery = null;
  app.screen?.unmount?.(); app.screen = null;
  if (vna) await vna.close().catch(() => {});
  showStart({ message });
}
app.disconnect = disconnect;
function lost(msg) { disconnect(msg); }

// Console log kept for the Unit screen
app.log = [];
function consoleLog(dir, text) {
  app.log.push({ dir, text: String(text), t: Date.now() });
  if (app.log.length > 400) app.log.splice(0, app.log.length - 400);
  app.onLog?.();
}

// ---------------------------------------------------------------- start screen
function showStart({ busy, message, error } = {}) {
  const box = h('div.box',
    h('div.mark', 'DT'),
    h('h1', 'DipStick Companion'),
    h('div.muted', { style: { margin: '-6px 0 14px' } }, `Version ${VERSION}`),
    h('p', 'See and control your NanoVNA-H4 from this computer: antenna checks, band scans, charts and calibration, the same way the unit shows them.'),
  );
  if (busy) box.append(h('p.busy', { role: 'status' }, busy));
  else {
    box.append(
      h('button.big-btn', { on: { click: () => attempt('usb') } }, 'Connect the NanoVNA'),
      h('button.alt', { on: { click: () => attempt('demo') } }, 'Try it with a simulated unit'),
    );
    if (message) box.append(h('p.err', { role: 'alert' }, message));
    if (error) box.append(h('p.err', { role: 'alert' }, error));
    box.append(h('div.steps', h('div', 'Plug the NanoVNA into a USB port and switch it on. If no port shows up, try a USB cable that carries data, and close other programs that use the port.'),
      h('p.muted', { style: { fontSize: '13px', marginTop: '10px' } }, 'A companion for the DipStick firmware by HamRadioDude, built on NanoVNA-D by DiSlord.')));
  }
  root.classList.add('starting');
  root.replaceChildren(h('div.start', box), creditEl());
  box.querySelector('.big-btn')?.focus();
}

async function attempt(kind) {
  try { await connect(kind); } catch (e) { showStart({ error: e.message }); }
}

window.addEventListener('beforeunload', () => { app.vna?.release(); });

document.title = `DipStick Companion ${VERSION}`;
showStart();
// Tell Electron the first screen is drawn, with its fonts, so the splash can hand over
document.fonts.ready.then(() => requestAnimationFrame(() => requestAnimationFrame(() => window.desktop?.ready?.())));
if (new URLSearchParams(location.search).has('demo')) attempt('demo');
