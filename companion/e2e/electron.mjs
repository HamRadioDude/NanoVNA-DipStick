// Start the real Electron app and check it loads, the bridge is there, and demo mode runs.
import { _electron as electron } from 'playwright';
const app = await electron.launch({ args: ['.', '--no-sandbox'], cwd: process.cwd() });
// The first window is the splash; wait for the main window (index.html) to appear
const isMain = (w) => /index\.html|:5173\/?$/.test(w.url());
let win = app.windows().find(isMain);
while (!win) { await new Promise((r) => setTimeout(r, 100)); win = app.windows().find(isMain); }
const errors = [];
win.on('pageerror', (e) => errors.push(e.message));
await win.waitForSelector('text=Connect the NanoVNA', { timeout: 20000 });
const bridge = await win.evaluate(() => ({ electron: !!window.desktop?.isElectron, serial: 'serial' in navigator }));
await win.click('text=Try it with a simulated unit');
await win.waitForFunction(() => /\d\.\d\d/.test(document.querySelector('.hero .huge')?.textContent || ''), null, { timeout: 20000 });
await win.screenshot({ path: '/tmp/electron.png' });
// requestPort goes through our picker: with no ports it must come back "no port chosen", not hang
await win.click('.menu button:has-text("Unit")');
await win.keyboard.press('F2');
await win.waitForSelector('text=Connect the NanoVNA');
await win.click('text=Connect the NanoVNA');
const picker = await win.waitForSelector('.dialog button:has-text("Cancel")', { timeout: 8000 }).catch(() => null);
const pickerShown = !!picker;
if (picker) await picker.click();
await win.waitForSelector('.err:has-text("No port")', { timeout: 15000 }).catch(() => {});
const err = await win.locator('.err').allInnerTexts();
console.log(JSON.stringify({ bridge, pickerShown, errors, err }));
await app.close();
