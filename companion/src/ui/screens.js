// The app's screens. Each mirrors a DipStick screen on the unit, laid out for a
// desktop window: readout on the left, graph on the right, four soft keys at the bottom.
import { h, clear, rating, watchSize } from './dom.js';
import { drawSwr, drawSmith, drawRX, meterPos } from './charts.js';
import { BANDS, GROUPS, MODES, bandEdges, modeTarget, modesFor, CAL_RANGES, SLOT_COUNT, COAX, MAX_POINTS } from '../lib/bands.js';
import { analyze, swrOf, zOf, returnLoss, fmtFreq, fmtSwr, fmtZ, parseFreq, indexAt, stars, verdict, rereference, cableLength } from '../lib/rf.js';
import { touchstone, csv, download, stamp } from '../lib/export.js';
import { captureToImageData } from '../lib/vna.js';

// ------------------------------------------------------------------ shared bits
async function pickBand(app) {
  const g = await app.dialog({
    title: 'Choose a band', options: GROUPS.map((gr) => ({
      value: gr, label: gr.name,
      detail: BANDS.slice(gr.first, gr.last + 1).map((b) => b.name).join(', '),
    })),
  });
  if (!g) return null;
  const b = await app.dialog({
    title: g.name, options: BANDS.slice(g.first, g.last + 1).map((b) => {
      const e = bandEdges(b.index, app.settings.region);
      return { value: b.index, label: b.name, detail: `${fmtFreq(e.lo)} to ${fmtFreq(e.hi)}`, tag: b.index === app.settings.band ? 'now' : null };
    }),
  });
  return b;
}

function row(k, v, cls = '') { return h('div.row', h('span.k', k), h('span.v.num', { class: cls }, v)); }

function freqField(value, onSet, label) {
  const inp = h('input.field.num', { type: 'text', value: fmtFreq(value), 'aria-label': label, spellcheck: false });
  const commit = () => {
    const f = parseFreq(inp.value);
    if (f && f >= 50000 && f <= 1500000000) onSet(f);
    else inp.value = fmtFreq(value);
  };
  inp.addEventListener('focus', () => { inp.value = (value / 1e6).toFixed(4).replace(/0+$/, '').replace(/\.$/, ''); inp.select(); });
  inp.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); commit(); inp.blur(); } if (e.key === 'Escape') { inp.value = fmtFreq(value); inp.blur(); } });
  inp.addEventListener('blur', commit);
  return inp;
}

function lcText(f, x) {
  if (!isFinite(x) || Math.abs(x) < 0.05) return 'resistive';
  const w = 2 * Math.PI * f;
  if (x > 0) { const l = x / w; return l >= 1e-6 ? `${(l * 1e6).toFixed(2)} µH` : `${(l * 1e9).toFixed(1)} nH`; }
  const c = -1 / (w * x); return c >= 1e-9 ? `${(c * 1e9).toFixed(2)} nF` : `${(c * 1e12).toFixed(1)} pF`;
}

function heroSwr(label, a, { flatNote } = {}) {
  const main = h('div.main', h('div.label', label));
  const side = h('div.side');
  if (!a) { main.append(h('div.huge.tone-muted', '–')); side.append(h('div.tag.tone-muted', 'Sweeping…')); }
  else if (a.open) { main.append(h('div.big.tone-warn', 'No load')); main.append(h('div.para', 'Check the coax and the connector.')); }
  else {
    main.append(h('div.huge.num', fmtSwr(a.tSwr)));
    const v = a.verdict;
    side.append(h('div.tag', { class: 'tone-' + v.tone }, v.tag), h('div.muted', flatNote && a.flat ? flatNote : v.note));
    if (a.stars && !a.flat) side.append(rating(a.stars));
  }
  return h('section.hero', { 'aria-live': 'polite' }, main, side);
}

const LS_SAVED = 'dt.saved';
function loadSaved() { try { return JSON.parse(localStorage.getItem(LS_SAVED) || '[]'); } catch { return []; } }
function storeSaved(list) { localStorage.setItem(LS_SAVED, JSON.stringify(list)); }

// ------------------------------------------------------------------ Antenna Check
function antennaCheck(app) {
  let el, graphEl, canvas, footEl, left, last = null, data = null, marker = null, unwatch;
  const ref = () => app.compare && app.compare.band === app.settings.band ? app.compare : null;
  const s = {
    title: 'Antenna Check', showsBand: true,
    // the band view, widened if a typed target sits outside it
    sweep: () => {
      const b = app.bandSweep(), t = app.targetHz();
      return { start: Math.min(b.start, Math.round(t * 0.99)), stop: Math.max(b.stop, Math.round(t * 1.01)), points: app.settings.points };
    },
    onSweep(d) { data = d; last = analyze(d.freqs, d.s11, app.targetHz(), app.settings.z0); renderLeft(); draw(); },
    async mount(page) {
      left = h('div.left');
      canvas = h('canvas', { 'aria-label': 'SWR across the band' });
      graphEl = h('div.graph', canvas);
      footEl = h('div.graph-foot');
      el = h('div.split', left, h('div.right', graphEl, footEl));
      page.append(el);
      canvas.addEventListener('mousemove', (e) => { if (!s.chart) return; const r = canvas.getBoundingClientRect(); marker = s.chart.indexAtX(e.clientX - r.left); draw(); });
      canvas.addEventListener('mouseleave', () => { marker = null; draw(); });
      unwatch = watchSize(graphEl, draw);
      renderLeft(); draw();
    },
    unmount() { unwatch?.(); },
    keys: () => [
      { label: 'Choose band', action: async () => { const b = await pickBand(app); if (b != null) { await app.setBand(b); restart(); } } },
      { label: '◀ Lower band', action: () => step(-1) },
      { label: 'Higher band ▶', action: () => step(1) },
      app.held ? { label: 'Run', primary: true, action: () => app.setHeld(false) }
        : { label: 'Save result', primary: true, disabled: !last || last.open, action: save },
    ],
    onKey(e) {
      if (e.key === 'ArrowLeft') step(-1);
      else if (e.key === 'ArrowRight') step(1);
      else if (e.key === ' ') { e.preventDefault(); app.setHeld(!app.held); }
    },
  };
  async function step(d) { await app.setBand(app.settings.band + d); restart(); }
  function restart() { last = null; data = null; renderLeft(); draw(); app.renderKeys(); app.requestSweep(); }
  function setTarget(f) { app.target = f; if (data) s.onSweep(data); else renderLeft(); }
  function setMode(m) { app.settings.mode = m; app.target = null; app.saveSettings(); if (data) s.onSweep(data); else renderLeft(); }

  function renderLeft() {
    const a = last;
    const band = app.band();
    const e = app.bandEdges();
    const rows = h('div.rows');
    const ok = a && a.valid && !a.open;
    let best = '–', bestCls = '';
    if (ok) {
      if (a.dipBelow) { best = `${fmtSwr(a.swr)} at low edge`; bestCls = 'warn'; }
      else if (a.dipAbove) { best = `${fmtSwr(a.swr)} at high edge`; bestCls = 'warn'; }
      else best = `${fmtSwr(a.swr)} at ${fmtFreq(a.fDip)}`;
    }
    rows.append(row('Best SWR', best, bestCls));
    rows.append(row('Z at target', ok ? fmtZ(a.tR, a.tX) : '–'));
    rows.append(row('2:1 width', ok ? (a.bwValid ? (a.bwEdgeLo || a.bwEdgeHi ? '>' : '') + fmtFreq(a.bw) : 'none') : '–'));
    if (ok && data) {
      const sl = swrOf(rereference(data.s11[indexAt(data.freqs, e.lo)], app.settings.z0));
      const sh = swrOf(rereference(data.s11[indexAt(data.freqs, e.hi)], app.settings.z0));
      rows.append(row('Band edges', `${fmtSwr(sl)}  ·  ${fmtSwr(sh)}`));
    } else rows.append(row('Band edges', '–'));
    rows.append(h('div.row', h('span.k', 'Target'), freqField(app.targetHz(), setTarget, 'Target frequency')));
    const modes = modesFor(app.settings.band, app.settings.region);
    rows.append(h('div.row', h('span.k', 'Mode'), h('div.chips', modes.map((m) => h('button.chip', {
      'aria-pressed': String(app.target == null && app.settings.mode === m.mode), on: { click: () => setMode(m.mode) }, title: fmtFreq(m.hz),
    }, m.name)))));

    const action = h('div.action');
    if (!app.calOn) {
      action.append(h('div', h('div.what.warn', { style: { fontSize: '20px' } }, 'Not calibrated'),
        h('div.muted', `No calibration on the unit covers ${band.name}. Readings are rough: calibrate first.`)));
    } else if (ok && a.trim) {
      const t = a.trim;
      const what = h('div.what', { class: t.dir === 0 ? 'good' : '' },
        t.dir < 0 ? h('span.arrow.down') : t.dir > 0 ? h('span.arrow.up') : '✓',
        t.text + (t.pct != null ? ` ${t.pct.toFixed(1)}%` : ''));
      const note = t.diff != null ? h('div.note', `dip is ${fmtFreq(t.diff)}`, h('br'), t.note) : h('div.note', t.note.replace('dip is ', 'dip is '), '');
      action.append(what, note);
    } else if (ok && a.flat) {
      action.append(h('div', h('div.what', { style: { fontSize: '20px', color: 'var(--para)' } }, 'No dip'),
        h('div.muted', 'Broadband antenna, dummy load or lossy coax.')));
    }
    clear(left, heroSwr('SWR at target', a), rows, action,
      h('div.section', h('p.muted', `${band.name}: ${fmtFreq(e.lo)} to ${fmtFreq(e.hi)}. ${app.held ? 'Held: press Run to sweep again.' : 'Sweeping live.'} Arrow keys change band, Space holds.`)));
    app.renderKeys();
  }

  function draw() {
    if (!canvas || !data) { footEl && clear(footEl, h('span', 'Waiting for the first sweep…')); if (canvas) drawSwr(canvas, { freqs: [0, 1], swr: [] }); return; }
    const e = app.bandEdges();
    const r = ref();
    s.chart = drawSwr(canvas, {
      freqs: data.freqs, swr: last.swrCurve, bandLo: e.lo, bandHi: e.hi, bandName: app.band().name,
      target: app.targetHz(), dip: last.open ? null : last.fDip, marker,
      ref: r ? { freqs: r.freqs, swr: r.swr } : null,
    });
    if (marker != null) {
      const g = data.s11[marker], z = zOf(g);
      clear(footEl, h('span.num', fmtFreq(data.freqs[marker])), h('span.num', `SWR ${fmtSwr(swrOf(rereference(g, app.settings.z0)))}`), h('span.num', fmtZ(z.r, z.x)));
    } else clear(footEl, h('span', r ? `Grey: saved ${r.name}` : 'Point at the graph to read any frequency'), h('span', `${data.freqs.length} points`));
  }

  function save() {
    if (!data || !last) return;
    const list = loadSaved();
    const band = app.band();
    const item = {
      id: Date.now(), name: `${band.name} ${new Date().toLocaleString()}`, band: app.settings.band, target: app.targetHz(),
      freqs: data.freqs, s11: data.s11.map(([a, b]) => [+a.toFixed(6), +b.toFixed(6)]),
      swr: last.swrCurve.map((x) => (isFinite(x) ? +x.toFixed(3) : 99)),
      summary: { tSwr: last.tSwr, swr: last.swr, fDip: last.fDip },
    };
    list.unshift(item);
    storeSaved(list.slice(0, 60));
    app.toast(`Saved ${band.name}: SWR ${fmtSwr(last.tSwr)} at target. Find it under Saved Results.`);
  }
  return s;
}

// ------------------------------------------------------------------ Multi-band Scan
function multiBand(app) {
  let el, tbody, group = GROUPS[0], running = false, stop = false, results = {};
  const s = {
    title: 'Multi-band Scan',
    async mount(page) {
      tbody = h('tbody');
      el = h('div',
        h('section.hero', h('div.main', h('div.label', 'Scan several bands in one go'),
          h('div.big', 'Where does this antenna work?'),
          h('div.para', 'Each band is swept once and rated by its best SWR. Open a row to look closer.')),
        ),
        h('div.section', h('div.chips', { style: { justifyContent: 'flex-start' } }, GROUPS.map((g) => h('button.chip', {
          'aria-pressed': String(g === group), on: { click: () => { if (running) return; group = g; results = {}; renderGroup(); } },
        }, g.name)))),
        h('table.list', h('thead', h('tr', h('th', 'Band'), h('th.r', 'Best SWR'), h('th.r', 'At'), h('th.r', 'Rating'), h('th.r', ''))), tbody),
      );
      page.append(el);
      renderGroup();
    },
    unmount() { stop = true; },
    keys: () => [
      running ? { label: 'Stop', action: () => { stop = true; } } : { label: 'Scan', primary: true, action: run },
      null, null, null,
    ],
  };
  function renderGroup() {
    el.querySelectorAll('.chip').forEach((c, i) => c.setAttribute('aria-pressed', String(GROUPS[i] === group)));
    clear(tbody, BANDS.slice(group.first, group.last + 1).map((b) => {
      const r = results[b.index];
      const v = r && !r.open ? verdict(r.swr) : null;
      return h('tr.click', { on: { click: async () => { if (running) return; await app.setBand(b.index); app.go('check'); } } },
        h('td', h('span.b', b.name)),
        h('td.r.num', r === 'busy' ? h('span.muted', 'sweeping…') : r ? (r.open ? h('span.tone-warn', 'no load') : h('span.b', { class: 'tone-' + v.tone }, fmtSwr(r.swr))) : h('span.muted', '–')),
        h('td.r.num', r && r !== 'busy' && !r.open ? (r.swr >= 3 ? h('span.muted', 'no match') : r.dipBelow ? 'below band' : r.dipAbove ? 'above band' : fmtFreq(r.fDip)) : ''),
        h('td.r', r && r !== 'busy' && !r.open && stars(r.swr) ? rating(stars(r.swr)) : ''),
        h('td.r.muted', r && r !== 'busy' && r.uncal ? 'no cal' : ''));
    }));
  }
  async function run() {
    running = true; stop = false; results = {}; app.renderKeys();
    const keepBand = app.settings.band;
    try {
      for (let b = group.first; b <= group.last && !stop; b++) {
        results[b] = 'busy'; renderGroup();
        const e = bandEdges(b, app.settings.region);
        await app.useRange(e.lo, e.hi);
        const d = await app.vna.scan(e.lo, e.hi, 51);
        const a = analyze(d.freqs, d.s11, e.lo + (e.hi - e.lo) / 2, app.settings.z0);
        results[b] = { ...a, uncal: !app.calOn };
        renderGroup();
      }
    } catch (e) { app.toast(e.message, true); }
    for (const k of Object.keys(results)) if (results[k] === 'busy') delete results[k];
    running = false; renderGroup(); app.renderKeys();
    await app.setBand(keepBand, { keepTarget: true });
  }
  return s;
}

// ------------------------------------------------------------------ Tune Mode
function tune(app) {
  let el, f = app.targetHz(), stepHz = 1000, v = null, bar;
  const STEPS = [100, 1000, 10000, 100000, 1000000];
  const s = {
    title: 'Tune Mode',
    sweep: () => ({ start: f - 500, stop: f + 500, points: 3, gap: 20 }),
    async mount(page) {
      el = h('div'); page.append(el);
      const e = bandEdges(app.settings.band, app.settings.region);
      await app.useRange(e.lo <= f && f <= e.hi ? e.lo : f - 500, e.lo <= f && f <= e.hi ? e.hi : f + 500);
      render();
    },
    onSweep(d) { const g = d.s11[1]; v = { g, swr: swrOf(rereference(g, app.settings.z0)), z: zOf(g), rl: returnLoss(rereference(g, app.settings.z0)) }; render(); },
    keys: () => [
      { label: `− ${fmtFreq(stepHz)}`, action: () => move(-1) },
      { label: `+ ${fmtFreq(stepHz)}`, action: () => move(1) },
      { label: 'Step', action: () => { stepHz = STEPS[(STEPS.indexOf(stepHz) + 1) % STEPS.length]; render(); app.renderKeys(); } },
      app.held ? { label: 'Run', primary: true, action: () => app.setHeld(false) } : { label: 'Hold', primary: true, action: () => app.setHeld(true) },
    ],
    onKey(e) {
      if (e.key === 'ArrowLeft' || e.key === 'ArrowDown') { e.preventDefault(); move(-1); }
      if (e.key === 'ArrowRight' || e.key === 'ArrowUp') { e.preventDefault(); move(1); }
    },
  };
  function move(d) { f = Math.max(50000, Math.min(1500000000, f + d * stepHz)); v = null; render(); }
  function render() {
    const hero = h('section.hero', { 'aria-live': 'polite' },
      h('div.main', h('div.label', 'SWR at ', fmtFreq(f)), h('div.huge.num', { class: v ? '' : 'tone-muted' }, v ? fmtSwr(v.swr) : '–')),
      h('div.side', v ? [h('div.tag', { class: 'tone-' + verdict(v.swr).tone }, verdict(v.swr).tag), rating(stars(v.swr))] : h('div.tag.tone-muted', '…')));
    bar = h('div', { style: { position: 'relative', height: '22px', margin: '18px 22px', background: 'var(--panel)', border: '1px solid var(--border)' } },
      h('div', { style: { position: 'absolute', left: `${meterPos(1.5) * 100}%`, top: 0, bottom: 0, width: '1px', background: 'var(--good)' } }),
      h('div', { style: { position: 'absolute', left: `${meterPos(2) * 100}%`, top: 0, bottom: 0, width: '1px', background: 'var(--warn)' } }),
      v ? h('div', { style: { position: 'absolute', left: 0, top: 0, bottom: 0, width: `${meterPos(v.swr) * 100}%`, background: 'var(--accent)' } }) : null);
    clear(el, hero,
      h('div.rows',
        h('div.row', h('span.k', 'Frequency'), freqField(f, (x) => { f = x; v = null; render(); }, 'Tune frequency')),
        h('div.row', h('span.k', 'Step'), h('div.chips', STEPS.map((st) => h('button.chip', { 'aria-pressed': String(st === stepHz), on: { click: () => { stepHz = st; render(); app.renderKeys(); } } }, fmtFreq(st))))),
        row('Impedance', v ? fmtZ(v.z.r, v.z.x) : '–'),
        row('Reactance as', v ? lcText(f, v.z.x) : '–'),
        row('Return loss', v ? `${v.rl.toFixed(1)} dB` : '–')),
      h('div.section', h('div.label.muted', 'SWR meter: 1 at the left, 3 and up at the right'), bar,
        h('p.muted', 'One frequency, read over and over: trim or tune while you watch. Arrow keys step the frequency.')));
    app.renderKeys();
  }
  return s;
}

// ------------------------------------------------------------------ Charts
function charts(app) {
  let el, canvas, graphEl, hero, data = null, marker = null, kind = 'swr', unwatch, chart;
  let range = null; // null: the band view
  const s = {
    title: 'Charts', showsBand: true,
    sweep: () => (range ? { ...range, points: app.settings.points } : { ...app.bandSweep(), points: app.settings.points }),
    onSweep(d) { const first = !data; data = d; if (marker == null || marker >= d.freqs.length) marker = indexAt(d.freqs, app.targetHz()); renderHero(); draw(); if (first) app.renderKeys(); },
    async mount(page) {
      canvas = h('canvas', { 'aria-label': 'Chart' });
      graphEl = h('div.graph', canvas);
      hero = h('div');
      const tabs = h('div.graph-tabs', [['swr', 'SWR'], ['smith', 'Smith'], ['rx', 'R + jX']].map(([k, label]) =>
        h('button.chip', { 'aria-pressed': String(k === kind), on: { click: (e) => { kind = k; tabs.querySelectorAll('.chip').forEach((c) => c.setAttribute('aria-pressed', String(c === e.currentTarget))); draw(); } } }, label)));
      const startF = h('input', { type: 'text', size: 10, placeholder: 'start MHz', 'aria-label': 'Start frequency' });
      const stopF = h('input', { type: 'text', size: 10, placeholder: 'stop MHz', 'aria-label': 'Stop frequency' });
      const rangeRow = h('div.btn-row', { style: { alignItems: 'center', marginBottom: '10px' } },
        h('span.muted', 'Range'),
        h('button.chip', { 'aria-pressed': 'true', on: { click: async (e) => { range = null; startF.value = ''; stopF.value = ''; mark(e.currentTarget); const b = app.bandSweep(), ed = app.bandEdges(); await app.useRange(b.start, b.stop, ed.lo, ed.hi); data = null; app.renderKeys(); app.requestSweep(); } } }, 'This band'),
        startF, stopF,
        h('button.chip', { on: { click: async (e) => {
          const a = parseFreq(startF.value), b = parseFreq(stopF.value);
          if (!a || !b || b <= a) { app.toast('Type a start and a stop frequency, stop above start, in MHz (or add kHz).', true); return; }
          range = { start: a, stop: b }; mark(e.currentTarget); await app.useRange(a, b); data = null; marker = null; app.renderKeys(); app.requestSweep();
        } } }, 'Sweep this range'));
      function mark(btn) { rangeRow.querySelectorAll('.chip').forEach((c) => c.setAttribute('aria-pressed', String(c === btn))); }
      el = h('div.split', h('div.left', hero), h('div.right', tabs, rangeRow, graphEl));
      page.append(el);
      canvas.addEventListener('mousemove', (e) => {
        if (!chart || !data) return;
        const r = canvas.getBoundingClientRect();
        marker = kind === 'smith' ? chart.indexAtXY(e.clientX - r.left, e.clientY - r.top) : chart.indexAtX(e.clientX - r.left);
        renderHero(); draw();
      });
      unwatch = watchSize(graphEl, draw);
      renderHero(); draw();
    },
    unmount() { unwatch?.(); },
    keys: () => [
      { label: '◀ Marker', action: () => moveMarker(-1), disabled: !data },
      { label: 'Marker ▶', action: () => moveMarker(1), disabled: !data },
      { label: 'Export', disabled: !data, action: exportData },
      app.held ? { label: 'Run', primary: true, action: () => app.setHeld(false) } : { label: 'Hold', primary: true, action: () => app.setHeld(true) },
    ],
    onKey(e) { if (e.key === 'ArrowLeft') moveMarker(-1); if (e.key === 'ArrowRight') moveMarker(1); },
  };
  function moveMarker(d) { if (!data) return; marker = Math.max(0, Math.min(data.freqs.length - 1, (marker ?? 0) + d)); renderHero(); draw(); }
  function renderHero() {
    if (!data || marker == null) { clear(hero, h('section.hero', h('div.main', h('div.label', 'Marker'), h('div.big.tone-muted', 'Sweeping…')))); return; }
    const f = data.freqs[marker], g = data.s11[marker], gr = rereference(g, app.settings.z0), z = zOf(g), sw = swrOf(gr);
    const v = verdict(sw);
    clear(hero,
      h('section.hero', h('div.main', h('div.label', 'Marker'), h('div.big.num', fmtFreq(f)), h('div.para.num', fmtZ(z.r, z.x))),
        h('div.side', h('div.label', 'SWR'), h('div.tag.num', { class: 'tone-' + v.tone }, fmtSwr(sw)), h('div.muted.num', `RL ${returnLoss(gr).toFixed(1)} dB`))),
      h('div.rows',
        row('Resistance', isFinite(z.r) ? `${z.r.toFixed(1)} Ω` : 'open'),
        row('Reactance', `${z.x.toFixed(1)} Ω`),
        row('Reactance as', lcText(f, z.x)),
        row('|Z|', isFinite(z.r) ? `${Math.hypot(z.r, z.x).toFixed(1)} Ω` : 'open'),
        row('Reflection', `${Math.hypot(g[0], g[1]).toFixed(3)} at ${(Math.atan2(g[1], g[0]) * 180 / Math.PI).toFixed(1)}°`),
        row('Sweep', `${fmtFreq(data.freqs[0])} to ${fmtFreq(data.freqs[data.freqs.length - 1])}`)),
      h('div.section', h('p.muted', 'Point at the chart or use the arrow keys to move the marker. Export saves this sweep as a Touchstone or CSV file.')));
  }
  function draw() {
    if (!canvas) return;
    if (!data) { drawSwr(canvas, { freqs: [0, 1], swr: [] }); return; }
    const e = app.bandEdges();
    if (kind === 'swr') chart = drawSwr(canvas, { freqs: data.freqs, swr: data.s11.map((g) => swrOf(rereference(g, app.settings.z0))), bandLo: range ? 0 : e.lo, bandHi: range ? 0 : e.hi, bandName: range ? '' : app.band().name, target: range ? 0 : app.targetHz(), marker });
    else if (kind === 'smith') chart = drawSmith(canvas, { s11: data.s11.map((g) => rereference(g, app.settings.z0)), marker });
    else { const zs = data.s11.map((g) => zOf(g)); chart = drawRX(canvas, { freqs: data.freqs, r: zs.map((z) => z.r), x: zs.map((z) => z.x), marker }); }
  }
  async function exportData() {
    const d = data;
    if (!d) return;
    const which = await app.dialog({ title: 'Export this sweep', options: [
      { value: 's1p', label: 'Touchstone (.s1p)', detail: 'For other RF programs and simulators' },
      { value: 'csv', label: 'Spreadsheet (.csv)', detail: 'Frequency, SWR, return loss, R, X' },
    ] });
    if (!which) return;
    const name = `dipstick-${range ? 'custom' : app.band().name}-${stamp()}`;
    if (which === 's1p') download(name + '.s1p', touchstone(d.freqs, d.s11, range ? 'custom range' : app.band().name));
    else download(name + '.csv', csv(d.freqs, d.s11), 'text/csv');
    app.toast('Exported ' + name + (which === 's1p' ? '.s1p' : '.csv'));
  }
  return s;
}

// ------------------------------------------------------------------ Cable Check
function cableCheck(app) {
  let el, res = null, busy = false;
  const units = () => app.settings.units;
  const s = {
    title: 'Cable Check',
    async mount(page) { app.demoPort('cable'); el = h('div'); page.append(el); render(); },
    unmount() { app.demoPort('antenna'); },
    keys: () => [
      { label: busy ? 'Measuring…' : 'Measure', primary: true, disabled: busy, action: measure },
      { label: units() === 'm' ? 'Show feet' : 'Show metres', action: () => { app.settings.units = units() === 'm' ? 'ft' : 'm'; app.saveSettings(); render(); app.renderKeys(); } },
      null, null,
    ],
  };
  const len = (m) => units() === 'm' ? `${m.toFixed(2)} m` : `${(m * 3.28084).toFixed(1)} ft`;
  function render() {
    const coax = COAX[app.settings.coax] || COAX[0];
    const hero = h('section.hero', h('div.main', h('div.label', `Length, ${coax.name} (VF ${coax.vf.toFixed(2)})`),
      h('div.huge.num', { class: res ? '' : 'tone-muted' }, res ? len(res.lengthM) : '–')),
      h('div.side', res ? [h('div.tag', { class: res.farEnd === 'short' ? 'tone-warn' : 'tone-good' }, res.farEnd === 'short' ? 'Shorted' : 'Open end'), h('div.muted', 'far end')] : h('div.tag.tone-muted', busy ? 'Measuring…' : 'Ready')));
    const rows = h('div.rows',
      h('div.row', h('span.k', 'Coax type'), h('div.chips', COAX.map((c, i) => h('button.chip', { 'aria-pressed': String(i === app.settings.coax), on: { click: () => { app.settings.coax = i; app.saveSettings(); if (res) recompute(); render(); } } }, c.name)))),
      row('Electrical delay', res ? `${(res.delayNs / 2).toFixed(2)} ns one way` : '–'));
    const loss = res?.loss?.length ? h('table.list', h('thead', h('tr', h('th', 'Band'), h('th.r', 'Loss, one way'))),
      h('tbody', res.loss.map((x) => h('tr', h('td', x.name), h('td.r.num', isFinite(x.db) ? `${x.db.toFixed(2)} dB` : '–', x.rough ? h('span.muted', ' (no cal)') : ''))))) : null;
    clear(el, hero, rows, loss,
      h('div.section', h('h2', 'How to measure'), h('p', 'Connect the cable to the S11 port (CH0) and leave the far end open, with nothing attached. Pick the coax type so the length comes out right, then press Measure.')));
  }
  let raw = null;
  function recompute() {
    const coax = COAX[app.settings.coax] || COAX[0];
    const c = cableLength(raw.a.freqs, raw.a.s11, coax.vf);
    res = { ...res, ...c };
  }
  async function measure() {
    busy = true; render(); app.renderKeys();
    try {
      await app.useRange(1500000, 31000000);
      const a = await app.vna.scan(1500000, 31000000, MAX_POINTS);
      const coax = COAX[app.settings.coax] || COAX[0];
      const c = cableLength(a.freqs, a.s11, coax.vf);
      // far end: phase at the lowest frequency, unwound back towards 0 Hz
      const g0 = a.s11[0];
      const ph0 = Math.atan2(g0[1], g0[0]) + 2 * Math.PI * a.freqs[0] * c.delayNs * 1e-9;
      const wrapped = Math.atan2(Math.sin(ph0), Math.cos(ph0));
      const farEnd = Math.abs(wrapped) > Math.PI / 2 ? 'short' : 'open';
      const hfCal = app.calOn;
      // VHF/UHF loss from a second sweep under the calibration for that range
      await app.useRange(45000000, 450000000);
      const b = await app.vna.scan(45000000, 450000000, MAX_POINTS);
      const vuCal = app.calOn;
      // loss per band: half the return loss of the open cable
      const pts = [['160m', 1850000], ['80m', 3650000], ['40m', 7150000], ['20m', 14175000], ['15m', 21225000], ['10m', 28500000], ['6m', 50300000], ['2m', 146000000], ['1.25m', 223500000], ['70cm', 440000000]];
      const loss = pts.map(([name, f]) => {
        const hf = f <= 31000000, g = hf ? a : b, i = indexAt(g.freqs, f);
        return { name, db: returnLoss(g.s11[i]) / 2, rough: hf ? !hfCal : !vuCal };
      });
      raw = { a, b };
      res = { ...c, farEnd, loss };
      if (!hfCal) app.toast('No calibration covers 1.5 to 31 MHz, so the length and loss are rough.', true);
    } catch (e) { app.toast(e.message, true); }
    busy = false; render(); app.renderKeys();
    await app.setBand(app.settings.band, { keepTarget: true });
  }
  return s;
}

// ------------------------------------------------------------------ Saved Results
function saved(app) {
  let el;
  const s = {
    title: 'Saved Results',
    async mount(page) { el = h('div'); page.append(el); render(); },
    keys: () => [null, null, null, null],
  };
  function render() {
    const list = loadSaved();
    if (!list.length) {
      clear(el, h('div.section', h('h2', 'Nothing saved yet'), h('p', 'On Antenna Check, press Save to keep a sweep. It shows here, and you can lay it under a new sweep to see what a trim changed.'),
        h('button.btn.primary', { on: { click: () => app.go('check') } }, 'Go to Antenna Check')));
      return;
    }
    const rowFor = (r) => {
      const name = BANDS[r.band]?.name || '';
      const actions = h('div.btn-row', { style: { justifyContent: 'flex-end' } },
        h('button.chip', { on: { click: async () => { app.compare = { ...r, name: new Date(r.id).toLocaleString() }; await app.setBand(r.band); app.go('check'); } } }, 'Compare'),
        h('button.chip', { on: { click: () => download(`dipstick-${name}-${r.id}.s1p`, touchstone(r.freqs, r.s11, name)) } }, '.s1p'),
        h('button.chip', { on: { click: () => download(`dipstick-${name}-${r.id}.csv`, csv(r.freqs, r.s11), 'text/csv') } }, '.csv'),
        h('button.chip', { on: { click: async () => {
          if (await app.dialog({ title: 'Delete this result?', text: 'It is removed from this computer.', confirm: 'Delete' })) { storeSaved(loadSaved().filter((x) => x.id !== r.id)); render(); }
        } } }, 'Delete'));
      return h('tr',
        h('td', h('span.b', name), ' ', h('span.muted', new Date(r.id).toLocaleString())),
        h('td.r.num', h('span.b', fmtSwr(r.summary.tSwr))),
        h('td.r.num', fmtFreq(r.summary.fDip)),
        h('td.r', actions));
    };
    const table = h('table.list',
      h('thead', h('tr', h('th', 'Result'), h('th.r', 'SWR at target'), h('th.r', 'Dip'), h('th.r', ''))),
      h('tbody', list.map(rowFor)));
    const comparing = app.compare ? h('div.section', h('p.muted', `Comparing with ${app.compare.name}.`),
      h('button.btn', { on: { click: () => { app.compare = null; render(); } } }, 'Stop comparing')) : null;
    clear(el, table, comparing);
  }
  return s;
}

// ------------------------------------------------------------------ Calibrate
function calibrate(app) {
  let el, stage = 'setup', range = null, done = {}, busy = false;
  const STD = [
    { id: 'open', name: 'Open', what: 'the OPEN standard (nothing connected inside)' },
    { id: 'short', name: 'Short', what: 'the SHORT standard' },
    { id: 'load', name: 'Load', what: 'the 50 Ω LOAD standard' },
  ];
  const s = {
    title: 'Calibrate',
    async mount(page) { el = h('div'); page.append(el); render(); },
    unmount() { if (stage !== 'setup' && stage !== 'done') abandon(); },
    keys: () => {
      if (stage === 'setup') return [null, null, null, null];
      if (stage === 'done') return [{ label: 'Antenna Check', primary: true, action: () => app.go('check') }, null, null, null];
      const i = STD.findIndex((x) => x.id === stage);
      return [
        { label: busy ? 'Measuring…' : `Measure ${STD[i].name}`, primary: true, disabled: busy, action: () => collect(STD[i].id) },
        { label: 'Cancel', disabled: busy, action: async () => { await abandon(); stage = 'setup'; render(); } },
        null, null,
      ];
    },
  };
  function slotFor(r) {
    if (r.slot != null) return r.slot;
    const sl = app.slots || [];
    const same = sl.find((x) => !x.empty && x.lo === r.lo && x.hi === r.hi && x.id >= CAL_RANGES.length);
    if (same) return same.id;
    const free = sl.find((x) => x.empty && x.id >= CAL_RANGES.length);
    return free ? free.id : CAL_RANGES.length + (app.settings.band & 3);
  }
  function render() {
    if (stage === 'setup') {
      const b = app.band(), bs = app.bandSweep();
      const ranges = [...CAL_RANGES, { name: `This band only (${b.name})`, lo: bs.start, hi: bs.stop, slot: null }];
      clear(el,
        h('section.hero', h('div.main', h('div.label', 'Calibrate'), h('div.big', 'Pick a range'),
          h('div.para', 'You need the open, short and 50 Ω load standards that came with the NanoVNA. The calibration is saved on the unit, so its own screens use it too.'))),
        h('table.list', h('tbody', ranges.map((r) => {
          const slot = slotFor(r), cur = (app.slots || []).find((x) => x.id === slot);
          return h('tr.click', { on: { click: () => start(r) } },
            h('td', h('span.b', r.name)), h('td.num', `${fmtFreq(r.lo)} to ${fmtFreq(r.hi)}`),
            h('td.r.muted', `slot ${slot}`, cur && !cur.empty ? ' (replaces the one there)' : ' (empty)'));
        }))),
        h('div.section', h('h2', 'On the unit'), h('p', 'The NanoVNA calibrates itself the same way from its own Calibrate screen, with an arrow pointing at the right connector. Use whichever is handier.')));
      app.renderKeys();
      return;
    }
    if (stage === 'done') {
      clear(el, h('section.hero', h('div.main', h('div.label', 'Calibration saved'), h('div.big.tone-good', `${range.name}`),
        h('div.para', `Saved in slot ${range.slot} on the unit, ${fmtFreq(range.lo)} to ${fmtFreq(range.hi)}.`))),
        h('div.section', h('p', 'Take the load off and connect your antenna.')));
      app.renderKeys();
      return;
    }
    const i = STD.findIndex((x) => x.id === stage);
    clear(el,
      h('div.progress', STD.map((x, j) => h('span', { class: done[x.id] ? 'done' : j === i ? 'now' : '' }, x.name)), h('span', { class: '' }, 'Save')),
      h('div.calstep', h('div', h('div.muted', `Step ${i + 1} of 3`), h('div.std', STD[i].name)),
        h('div', h('p.para', { style: { fontSize: '18px', margin: 0 } }, `Screw ${STD[i].what} onto the S11 port (CH0, the port that sends), finger tight. Then press Measure ${STD[i].name}.`),
          h('p.muted', `${range.name}: ${fmtFreq(range.lo)} to ${fmtFreq(range.hi)}, ${range.points} points. This saves to slot ${range.slot}.`))));
    app.renderKeys();
  }
  async function start(r) {
    range = { ...r, slot: slotFor(r) };
    const cur = (app.slots || []).find((x) => x.id === range.slot);
    const ok = await app.dialog({
      title: `Calibrate ${r.name}?`,
      text: `This sweeps ${fmtFreq(r.lo)} to ${fmtFreq(r.hi)} with each standard, then saves to slot ${range.slot} on the unit${cur && !cur.empty ? ', replacing the calibration saved there' : ''}.`,
      confirm: 'Start',
    });
    if (!ok) return;
    try {
      app.stopSweep();
      range.points = await app.vna.setSweep(r.lo, r.hi, MAX_POINTS);
      await app.vna.calReset();
      done = {}; stage = 'open'; render();
    } catch (e) { app.toast(e.message, true); }
  }
  async function collect(std) {
    busy = true; app.renderKeys();
    try {
      app.demoPort(std);
      await app.vna.calCollect(std);
      done[std] = true;
      const next = STD[STD.findIndex((x) => x.id === std) + 1];
      if (next) stage = next.id;
      else {
        await app.vna.calDone();
        await app.vna.saveSlot(range.slot);
        await app.refreshSlots();
        await app.setBand(app.settings.band, { keepTarget: true });
        stage = 'done';
        app.demoPort('antenna');
      }
    } catch (e) { app.toast(e.message, true); }
    busy = false; render();
  }
  async function abandon() {
    app.demoPort('antenna');
    // the saved slots are untouched; load the right one back
    try { app.slot = -1; app.calOn = false; await app.setBand(app.settings.band, { keepTarget: true }); } catch { /* ignore */ }
  }
  return s;
}

// ------------------------------------------------------------------ Unit
function unit(app) {
  let el, shot = null, turns = 1, consoleEl;
  const DANGER = /^(clearconfig|reset|save|saveconfig|cal\s|touchcal|sd_delete|config|usart|threshold|tcxo|offset|dac)/;
  const s = {
    title: 'Unit',
    async mount(page) { el = h('div'); page.append(el); render(); app.onLog = () => renderLog(); },
    unmount() { app.onLog = null; },
    keys: () => [
      { label: 'Screenshot', primary: true, action: takeShot },
      { label: 'Disconnect', action: () => app.disconnect('Disconnected. The unit is back on its own screens.') },
      null, null,
    ],
  };
  function render() {
    const i = app.info || {};
    consoleEl = h('div.console', { 'aria-label': 'Console log', tabindex: 0 });
    const input = h('input', { type: 'text', placeholder: 'Type a command, for example: version', style: { flex: 1 }, 'aria-label': 'Command', spellcheck: false });
    input.addEventListener('keydown', async (e) => {
      if (e.key !== 'Enter' || !input.value.trim()) return;
      e.preventDefault();
      const cmd = input.value.trim();
      if (DANGER.test(cmd) && !(await app.dialog({ title: 'Send this command?', text: `"${cmd}" changes settings or saved data on the unit.`, confirm: 'Send' }))) return;
      input.value = '';
      app.stopSweep();
      try { await app.vna.raw(cmd); } catch (err) { app.toast(err.message, true); }
    });
    clear(el,
      h('section.hero', h('div.main', h('div.label', 'Connected unit'), h('div.big', i.board || 'NanoVNA'),
        h('div.para', [i.dipstick ? `DipStick ${i.dipstick}` : 'Not DipStick firmware', `NanoVNA-D ${i.base || i.version || '?'}`, app.kind === 'demo' ? 'simulated' : null].filter(Boolean).join(', ')),
        h('div.muted', `DipStick Companion ${app.version}`)),
        h('div.side', h('div.label', 'Battery'), h('div.tag.num', app.battery != null ? `${(app.battery / 1000).toFixed(2)} V` : '–'))),
      h('table.list', h('thead', h('tr', h('th', 'Calibration slot'), h('th', 'Range'), h('th.r', 'Points'), h('th.r', ''))),
        h('tbody', (app.slots || []).map((sl) => h('tr', h('td', h('span.b', String(sl.id))),
          h('td.num', sl.empty ? h('span.muted', 'empty') : `${fmtFreq(sl.lo)} to ${fmtFreq(sl.hi)}`),
          h('td.r.num', sl.empty ? '' : sl.points),
          h('td.r', sl.id === app.slot && app.calOn ? h('span.tone-good', 'in use') : ''))))),
      h('div.section', h('h2', 'Screen'), shot ? h('div', h('div.shot', shot), h('div.btn-row', { style: { marginTop: '10px' } },
        h('button.btn', { on: { click: () => { turns = (turns + 1) % 4; drawShot(); } } }, 'Turn'),
        h('button.btn', { on: { click: () => shot.toBlob((b) => download(`dipstick-screen-${stamp()}.png`, b)) } }, 'Save PNG'))) : h('p', 'Press Screenshot to copy what the unit shows right now.')),
      h('div.section', h('h2', 'Console'), h('p.muted', 'Every command the app sends, and the replies. You can type the firmware\'s own commands here; ones that change saved data ask first.'),
        consoleEl, h('div.btn-row', { style: { marginTop: '8px' } }, input)));
    renderLog();
    if (shot) drawShot();
  }
  function renderLog() {
    if (!consoleEl) return;
    const lines = app.log.slice(-300).filter((l) => !/^(scan_bin |scan |\[\d+ bytes\]|vbat$|\d+ mV$)/.test(l.text)).slice(-150);
    clear(consoleEl, lines.map((l) => h('div', { class: l.dir === '>' ? 'in' : '' }, (l.dir === '>' ? 'ch> ' : '') + l.text)));
    consoleEl.scrollTop = consoleEl.scrollHeight;
  }
  let cap = null;
  async function takeShot() {
    app.stopSweep();
    try {
      cap = await app.vna.capture();
      shot = h('canvas');
      render();
    } catch (e) { app.toast(e.message, true); }
  }
  function drawShot() {
    const img = captureToImageData(cap, turns);
    shot.width = img.width; shot.height = img.height;
    shot.getContext('2d').putImageData(new ImageData(img.data, img.width, img.height), 0, 0);
  }
  return s;
}

// ------------------------------------------------------------------ Settings
function settingsScreen(app) {
  let el;
  const S = app.settings;
  const s = {
    title: 'Settings',
    async mount(page) { el = h('div'); page.append(el); render(); },
    keys: () => [null, null, null, null],
  };
  const choice = (label, key, opts, after) => h('div.row', h('span.k', label), h('div.chips', opts.map(([v, name]) =>
    h('button.chip', { 'aria-pressed': String(S[key] === v), on: { click: () => { S[key] = v; app.saveSettings(); after?.(); render(); } } }, name))));
  function render() {
    clear(el, h('div.rows',
      choice('Theme', 'theme', [['dt', 'DT'], ['night', 'Night'], ['day', 'Day'], ['phosphor', 'Phosphor'], ['cbsafe', 'CB safe']], () => { document.documentElement.dataset.theme = S.theme; }),
      choice('ITU region', 'region', [[1, 'Region 1'], [2, 'Region 2'], [3, 'Region 3']], () => { app.target = null; }),
      choice('Sweep points', 'points', [[51, '51 fast'], [101, '101'], [201, '201 fine']]),
      choice('Port impedance', 'z0', [[50, '50 Ω'], [75, '75 Ω']]),
      choice('Lengths in', 'units', [['m', 'metres'], ['ft', 'feet']]),
    ), h('div.section', h('p.muted', 'Region sets the band edges and the mode targets, as on the unit. 75 Ω works out SWR against 75 Ω for TV coax and similar; calibration stays against the 50 Ω load. These settings are kept on this computer.')),
    h('div.section', h('h2', 'Keys'), h('p.para', 'F1 to F4 press the four keys at the bottom. Ctrl+1 to Ctrl+9 open the screens in the menu. Arrow keys change band or move the marker.')));
    app.renderMenu();
  }
  return s;
}

export const SCREENS = [
  { id: 'check', title: 'Antenna Check', hint: (a) => a.band().name, create: antennaCheck },
  { id: 'multi', title: 'Multi-band Scan', hint: () => 'HF', create: multiBand },
  { id: 'tune', title: 'Tune Mode', hint: () => 'one freq', create: tune },
  { id: 'charts', title: 'Charts', hint: () => 'SWR, Smith', create: charts },
  { id: 'cable', title: 'Cable Check', hint: (a) => (COAX[a.settings.coax] || COAX[0]).name, create: cableCheck },
  { id: 'saved', title: 'Saved Results', hint: () => { const n = loadSaved().length; return n ? `${n} saved` : ''; }, create: saved },
  { id: 'cal', title: 'Calibrate', hint: (a) => (a.calOn ? 'OK' : 'needed'), create: calibrate, gap: true },
  { id: 'unit', title: 'Unit', hint: () => 'screen, console', create: unit },
  { id: 'settings', title: 'Settings', hint: (a) => `Region ${a.settings.region}`, create: settingsScreen },
];

void MODES; void modeTarget; void SLOT_COUNT;
