// Electron shell: one window, Web Serial allowed, and our own port picker.
const { app, BrowserWindow, ipcMain, session, shell } = require('electron');
const path = require('path');

let win;
let splash;
let pendingPick = null;
const SPLASH_MIN_MS = 2600; // long enough to see the sweep, short enough not to wait on it
const SPLASH_MAX_MS = 60000; // if the page never says it's ready, show it anyway
const TITLE = `DipStick Companion ${app.getVersion().replace(/\.0$/, '')}`;
let splashLoaded = false;
const queued = [];
const page = (name) => (process.env.VITE_DEV_URL ? null : path.join(__dirname, '..', 'dist', name));

// Splash: a small frameless window with the H4 and a sweep that fills as the app loads
function createSplash() {
  splash = new BrowserWindow({
    width: 760, height: 420, frame: false, resizable: false, movable: true, transparent: true,
    backgroundColor: '#00000000', show: false, alwaysOnTop: true, skipTaskbar: false, center: true,
    title: TITLE, icon: path.join(__dirname, '..', 'build', 'icon.png'),
    webPreferences: { contextIsolation: true, sandbox: true },
  });
  splash.on('page-title-updated', (e) => e.preventDefault());
  splash.once('ready-to-show', () => splash.show());
  splash.webContents.once('did-finish-load', () => { splashLoaded = true; queued.splice(0).forEach((js) => run(js)); });
  if (process.env.VITE_DEV_URL) splash.loadURL(process.env.VITE_DEV_URL + 'splash/splash.html');
  else splash.loadFile(page(path.join('splash', 'splash.html')));
}
function run(js) {
  if (!splash || splash.isDestroyed()) return Promise.resolve();
  if (!splashLoaded) { queued.push(js); return Promise.resolve(); }
  return splash.webContents.executeJavaScript(js).catch(() => {});
}
const progress = (p, text) => run(`setProgress(${p}, ${JSON.stringify(text)})`);

function createWindow() {
  const started = Date.now();
  win = new BrowserWindow({
    width: 1280, height: 820, minWidth: 980, minHeight: 640,
    backgroundColor: '#000000',
    title: TITLE,
    autoHideMenuBar: true,
    show: false,
    webPreferences: { preload: path.join(__dirname, 'preload.cjs'), contextIsolation: true, sandbox: true },
  });

  // keep the version in the title bar: the page's own <title> must not replace it
  win.on('page-title-updated', (e) => e.preventDefault());

  const ses = win.webContents.session;
  ses.setPermissionCheckHandler((_wc, permission) => permission === 'serial');
  ses.setDevicePermissionHandler((details) => details.deviceType === 'serial');

  // navigator.serial.requestPort() lands here: hand the list to the page to show
  ses.on('select-serial-port', (event, portList, _wc, callback) => {
    if (process.env.DT_DEBUG) console.log('select-serial-port', portList.length);
    event.preventDefault();
    if (pendingPick) pendingPick('');
    pendingPick = (id) => { pendingPick = null; callback(id || ''); };
    win.webContents.send('serial-ports', simplify(portList));
  });
  ses.on('serial-port-added', (_e, port) => win.webContents.send('serial-port-added', simplify([port])[0]));
  ses.on('serial-port-removed', (_e, port) => win.webContents.send('serial-port-removed', simplify([port])[0]));

  // Links open in the browser, not in the app
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https:\/\//i.test(url)) shell.openExternal(url);
    return { action: 'deny' };
  });
  // The window only ever shows the app itself
  win.webContents.on('will-navigate', (e, url) => { if (url !== win.webContents.getURL()) e.preventDefault(); });

  progress(0.25, 'Opening the window');
  win.webContents.once('did-start-loading', () => progress(0.45, 'Loading the screens'));
  win.webContents.once('dom-ready', () => progress(0.7, 'Getting the serial port ready'));
  win.webContents.once('did-finish-load', () => progress(0.85, 'Drawing the first screen'));
  // The splash stays up, still sweeping, until the page has drawn its first screen
  let shown = false;
  const handOver = () => {
    if (shown) return; shown = true;
    progress(1, 'Ready');
    const wait = Math.max(700, SPLASH_MIN_MS - (Date.now() - started));
    setTimeout(async () => {
      await run('finish()');
      if (splash && !splash.isDestroyed()) splash.destroy();
      splash = null;
      win.show();
      win.focus();
    }, wait);
  };
  ipcMain.once('app-ready', handOver);
  setTimeout(handOver, SPLASH_MAX_MS);
  win.webContents.once('render-process-gone', handOver);

  if (process.env.VITE_DEV_URL) win.loadURL(process.env.VITE_DEV_URL);
  else win.loadFile(page('index.html'));
}

function simplify(list) {
  return list.map((p) => ({
    portId: p.portId,
    portName: p.portName || '',
    displayName: p.displayName || '',
    vendorId: p.vendorId ? parseInt(p.vendorId, 10) : null,
    productId: p.productId ? parseInt(p.productId, 10) : null,
  }));
}

ipcMain.on('serial-port-chosen', (_e, id) => { if (process.env.DT_DEBUG) console.log('chosen', JSON.stringify(id), !!pendingPick); if (pendingPick) pendingPick(id); });

// The splash goes up first, and the app loads behind it at the same time
app.whenReady().then(() => {
  createSplash();
  run(`setVersion(${JSON.stringify(TITLE.replace('DipStick Companion ', ''))})`);
  progress(0.1, 'Starting');
  createWindow();
});
app.on('window-all-closed', () => app.quit());
