// End-to-end check of every screen against the simulated unit (demo mode).
// Usage: npm run build && npx vite preview --port 4173 & node e2e/run.mjs
import { chromium } from 'playwright';
import assert from 'node:assert/strict';
const base = process.argv[2] || 'http://localhost:4173/';
const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined });
const page = await browser.newPage({ viewport: { width: 1280, height: 820 }, acceptDownloads: true });
const errors = [];
page.on('pageerror', (e) => errors.push(e.message));
const results = [];
async function step(name, fn) {
  try { await fn(); results.push(['ok', name]); } catch (e) { results.push(['FAIL', name, e.message.split('\n')[0], await page.evaluate(() => document.querySelector('.toast')?.textContent + ' | keys: ' + [...document.querySelectorAll('.keys button')].map((b) => b.textContent).join('/') + ' | title: ' + document.querySelector('.status .title')?.textContent).catch(() => '')]); await page.screenshot({ path: '/tmp/fail-' + results.length + '.png' }); }
}
const text = (sel) => page.locator(sel).first().innerText();
const menu = (name) => page.click(`.menu button:has-text("${name}")`);

await page.goto(base);
await step('start screen offers connect and demo', async () => {
  assert.ok(await page.isVisible('text=Connect the NanoVNA'));
  await page.click('text=Try it with a simulated unit');
  await page.waitForSelector('.menu button', { timeout: 15000 });
});
await step('antenna check shows a live SWR and a trim hint', async () => {
  await page.waitForFunction(() => /\d\.\d\d/.test(document.querySelector('.hero .huge')?.textContent || ''), null, { timeout: 15000 });
  assert.match(await text('.action .what'), /Shorten|Lengthen|On target/);
  assert.match(await text('.status'), /20m/);
  assert.match(await text('.status'), /CAL OK/);
});
await step('next band moves to 17m and keeps sweeping', async () => {
  await page.keyboard.press('F3');
  await page.waitForFunction(() => document.querySelector('.status').textContent.includes('17m'));
  await page.waitForFunction(() => /\d\.\d\d|HI/.test(document.querySelector('.hero .huge')?.textContent || ''), null, { timeout: 15000 });
  await page.keyboard.press('F2');
  await page.waitForFunction(() => document.querySelector('.status').textContent.includes('20m'));
});
await step('band picker opens groups then bands', async () => {
  await page.keyboard.press('F1');
  await page.click('.dialog button:has-text("VHF / UHF")');
  await page.click('.dialog button:has-text("2m")');
  await page.waitForFunction(() => document.querySelector('.status').textContent.includes('2m'));
  await page.keyboard.press('F1');
  await page.click('.dialog button:has-text("HF")');
  await page.click('.dialog .n:text-is("20m")');
  await page.waitForFunction(() => document.querySelector('.status').textContent.includes('20m'));
});
await step('typed target and mode change the target', async () => {
  await page.click('.chip:has-text("SSB")');
  assert.equal(await page.inputValue('input.field'), '14.250 MHz');
  await page.fill('input.field', '14.1');
  await page.press('input.field', 'Enter');
  assert.equal(await page.inputValue('input.field'), '14.100 MHz');
});
await step('save a result and see it under Saved Results', async () => {
  await page.waitForFunction(() => /\d\.\d\d/.test(document.querySelector('.hero .huge')?.textContent || ''));
  await page.keyboard.press('F4');
  await menu('Saved Results');
  await page.waitForSelector('table.list tbody tr');
  assert.equal(await page.locator('table.list tbody tr').count(), 1);
  await page.click('.chip:has-text("Compare")');
  await page.waitForSelector('text=Grey: saved', { timeout: 10000 });
});
await step('charts: marker, Smith and R+jX, export', async () => {
  await menu('Charts');
  await page.waitForFunction(() => document.querySelector('.hero .big')?.textContent.includes('MHz'), null, { timeout: 15000 });
  const before = await text('.hero .big');
  await page.keyboard.press('F2'); await page.keyboard.press('F2');
  assert.notEqual(await text('.hero .big'), before);
  await page.click('.chip:has-text("Smith")');
  await page.click('.chip:has-text("R + jX")');
  await page.keyboard.press('F3');
  const [dl] = await Promise.all([page.waitForEvent('download'), page.click('.dialog button:has-text("Touchstone")')]);
  assert.match(dl.suggestedFilename(), /\.s1p$/);
  await page.fill('input[aria-label="Start frequency"]', '7');
  await page.fill('input[aria-label="Stop frequency"]', '7.3');
  await page.click('text=Sweep this range');
  await page.waitForFunction(() => document.querySelector('.rows')?.textContent.includes('7.000 MHz to 7.300 MHz'), null, { timeout: 15000 });
});
await step('tune mode reads one frequency and steps', async () => {
  await menu('Tune Mode');
  await page.waitForFunction(() => /\d\.\d\d|HI/.test(document.querySelector('.hero .huge')?.textContent || ''), null, { timeout: 15000 });
  const f0 = await page.inputValue('input.field');
  await page.keyboard.press('F2');
  assert.notEqual(await page.inputValue('input.field'), f0);
});
await step('multi-band scan rates every HF band', async () => {
  await menu('Multi-band Scan');
  await page.keyboard.press('F1');
  await page.waitForFunction(() => document.querySelector('.keys button')?.textContent.startsWith('Scan'), null, { timeout: 60000 });
  const swrs = await page.locator('table.list tbody td:nth-child(2)').allInnerTexts();
  assert.equal(swrs.length, 10);
  assert.ok(swrs.every((t) => /\d|HI|no load/.test(t)), swrs.join(','));
});
await step('cable check measures the simulated 10.4 m cable', async () => {
  await menu('Cable Check');
  await page.keyboard.press('F1');
  await page.waitForFunction(() => / m$/.test(document.querySelector('.hero .huge')?.textContent || ''), null, { timeout: 30000 });
  const m = parseFloat(await text('.hero .huge'));
  assert.ok(Math.abs(m - 10.4) < 0.6, 'length ' + m);
  assert.match(await text('.hero .tag'), /Open end/);
});
await step('calibrate HF all: open, short, load, saved to slot 0', async () => {
  await menu('Calibrate');
  await page.click('tr:has-text("HF all")');
  await page.click('.dialog .primary');
  for (const s of ['Open', 'Short', 'Load']) {
    await page.waitForSelector(`.keys button:has-text("Measure ${s}")`);
    await page.keyboard.press('F1');
  }
  await page.waitForSelector('text=Calibration saved', { timeout: 20000 });
  assert.match(await text('.status'), /CAL OK/);
});
await step('this band only calibration lands in slot 3', async () => {
  await page.click('.menu button:has-text("Calibrate")');
  await page.click('tr:has-text("This band only")');
  await page.click('.dialog .primary');
  for (const s of ['Open', 'Short', 'Load']) { await page.waitForSelector(`.keys button:has-text("Measure ${s}")`); await page.keyboard.press('F1'); }
  await page.waitForSelector('text=Calibration saved', { timeout: 20000 });
  await menu('Unit');
  assert.match(await page.locator('table.list tbody tr').nth(3).innerText(), /13\.825 MHz to 14\.525 MHz/);
});
await step('unit: screenshot and console', async () => {
  await page.keyboard.press('F1');
  await page.waitForSelector('.shot canvas', { timeout: 15000 });
  const size = await page.evaluate(() => { const c = document.querySelector('.shot canvas'); return [c.width, c.height]; });
  assert.deepEqual(size, [320, 480]);
  await page.fill('input[aria-label="Command"]', 'version');
  await page.press('input[aria-label="Command"]', 'Enter');
  await page.waitForFunction(() => document.querySelector('.console').textContent.includes('1.2.52'));
  await page.fill('input[aria-label="Command"]', 'clearconfig 1234');
  await page.press('input[aria-label="Command"]', 'Enter');
  await page.waitForSelector('.dialog:has-text("changes settings")');
  await page.keyboard.press('Escape');
});
await step('settings: theme and region apply', async () => {
  await menu('Settings');
  await page.click('.chip:has-text("Day")');
  assert.equal(await page.evaluate(() => document.documentElement.dataset.theme), 'day');
  await page.click('.chip:has-text("Region 1")');
  await menu('Antenna Check');
  await page.click('.chip:has-text("Band")');
  assert.equal(await page.inputValue('input.field'), '14.175 MHz');
  await menu('Settings'); await page.click('.chip:has-text("DT")'); await page.click('.chip:has-text("Region 2")');
});
await step('disconnect returns to the start screen', async () => {
  await menu('Unit');
  await page.keyboard.press('F2');
  await page.waitForSelector('text=Connect the NanoVNA');
});
await step('no page errors', async () => { assert.deepEqual(errors, []); });

for (const r of results) console.log(r.join('  '));
await browser.close();
process.exit(results.some((r) => r[0] === 'FAIL') ? 1 : 0);
