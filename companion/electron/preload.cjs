// The page's only bridge to Electron: the serial port picker.
const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('desktop', {
  isElectron: true,
  onSerialPorts: (cb) => ipcRenderer.on('serial-ports', (_e, list) => cb(list)),
  onPortAdded: (cb) => ipcRenderer.on('serial-port-added', (_e, p) => cb(p)),
  onPortRemoved: (cb) => ipcRenderer.on('serial-port-removed', (_e, p) => cb(p)),
  choosePort: (id) => ipcRenderer.send('serial-port-chosen', id || ''),
  ready: () => ipcRenderer.send('app-ready'),
});
