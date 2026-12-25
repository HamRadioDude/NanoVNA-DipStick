import { defineConfig } from 'vite';
import { readFileSync } from 'node:fs';
const pkg = JSON.parse(readFileSync(new URL('./package.json', import.meta.url)));
export default defineConfig({
  define: { __APP_VERSION__: JSON.stringify(pkg.version) },
  root: 'src',
  base: './',
  build: { outDir: '../dist', emptyOutDir: true, target: 'chrome120' },
  server: { port: 5173, strictPort: true },
});
