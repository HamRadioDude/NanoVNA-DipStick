const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const html = fs.readFileSync('esp32/main/webgui.html', 'utf8');
const scriptMatch = html.match(/<script>([\s\S]*?)<\/script>/);
assert.ok(scriptMatch, 'WebGUI inline script exists');
const script = scriptMatch[1];
new vm.Script(script);

assert.match(html, /<main id="appContent" class="hidden">/,
             'all device controls start hidden');
assert.match(html, /id="themeControl" class="theme-control hidden"/,
             'theme control starts hidden');
assert.match(html, /id="deviceStatus" class="muted hidden"/,
             'device status starts hidden');
assert.match(html, /<form id="connectForm" class="auth">/,
             'login form remains visible before authentication');

const connectStart = script.indexOf('async function connect()');
assert.notEqual(connectStart, -1, 'connect flow exists');
const wifiStatusCheck = script.indexOf('await refreshWifiStatus()', connectStart);
const reveal = script.indexOf('setAuthenticatedContent(true);', connectStart);
assert.ok(wifiStatusCheck >= 0 && reveal > wifiStatusCheck,
          'protected content is revealed only after the bearer-protected Wi-Fi status succeeds');
assert.match(script, /response\.status === 401[\s\S]*?setAuthenticatedContent\(false\)/,
             'expired sessions hide protected content again');
assert.match(script, /api\('\/api\/v1\/wifi\/scan',\s*'GET',\s*undefined,\s*WIFI_SCAN_TIMEOUT_MS\)/,
             'network scans use the authenticated API helper with a bounded timeout');

function makeElement() {
  const classes = new Set();
  return {
    classes,
    classList: {
      toggle(name, force) {
        if (force) classes.add(name);
        else classes.delete(name);
      }
    }
  };
}

const elements = new Map([
  ['connectForm', makeElement()],
  ['appContent', makeElement()],
  ['deviceStatus', makeElement()],
  ['themeControl', makeElement()],
  ['wifiLoginHint', makeElement()]
]);
const helperMatch = script.match(/function setAuthenticatedContent\(visible\) \{[\s\S]*?\n    \}/);
assert.ok(helperMatch, 'authentication visibility helper exists');
const runHelper = new vm.Script(`${helperMatch[0]}; setAuthenticatedContent(visible);`);
const context = {
  $: id => elements.get(id),
  visible: false
};
runHelper.runInNewContext(context);
assert.ok(!elements.get('connectForm').classes.has('hidden'),
          'login form is visible before authentication');
for (const id of ['appContent', 'deviceStatus', 'themeControl'])
  assert.ok(elements.get(id).classes.has('hidden'), `${id} is hidden before login`);
assert.ok(!elements.get('wifiLoginHint').classes.has('hidden'),
          'login hint is visible before login');

context.visible = true;
runHelper.runInNewContext(context);
assert.ok(elements.get('connectForm').classes.has('hidden'),
          'login form is hidden after authentication');
for (const id of ['appContent', 'deviceStatus', 'themeControl'])
  assert.ok(!elements.get(id).classes.has('hidden'), `${id} is shown after login`);
assert.ok(elements.get('wifiLoginHint').classes.has('hidden'),
          'login hint is hidden after login');

context.visible = false;
runHelper.runInNewContext(context);
assert.ok(!elements.get('connectForm').classes.has('hidden'),
          'login form is shown again after the session expires');
for (const id of ['appContent', 'deviceStatus', 'themeControl'])
  assert.ok(elements.get(id).classes.has('hidden'), `${id} is hidden after the session expires`);

console.log('WebGUI authentication gate tests passed');