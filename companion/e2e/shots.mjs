// Drive the app in demo mode and take screenshots of every screen.
import { chromium } from 'playwright';
const url = process.argv[2] || 'http://localhost:4173/?demo';
const out = process.argv[3] || '/tmp/shots';
const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined });
const page = await browser.newPage({ viewport: { width: 1280, height: 820 } });
const errors = [];
page.on('pageerror', (e) => errors.push(e.message));
page.on('console', (m) => { if (m.type() === 'error') errors.push(m.text()); });
await page.goto(url.replace('?demo', ''));
await page.screenshot({ path: `${out}/00-start.png` });
await page.goto(url);
await page.waitForSelector('.menu button', { timeout: 15000 });
await page.waitForFunction(() => document.querySelector('.hero .huge')?.textContent.match(/\d/), null, { timeout: 15000 });
await page.waitForTimeout(600);
await page.screenshot({ path: `${out}/01-check.png` });
const screens = ['Multi-band Scan', 'Tune Mode', 'Charts', 'Cable Check', 'Saved Results', 'Calibrate', 'Unit', 'Settings'];
let n = 2;
for (const s of screens) {
  await page.click(`.menu button:has-text("${s}")`);
  await page.waitForTimeout(1200);
  await page.screenshot({ path: `${out}/${String(n++).padStart(2, '0')}-${s.split(' ')[0].toLowerCase()}.png` });
}
console.log(JSON.stringify({ errors }, null, 1));
await browser.close();
