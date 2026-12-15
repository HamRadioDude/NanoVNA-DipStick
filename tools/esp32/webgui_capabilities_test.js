const assert = require('node:assert/strict');
const fs = require('node:fs');

const html = fs.readFileSync('esp32/main/webgui.html', 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)?.[1];
assert.ok(script, 'WebGUI inline script exists');
new (require('node:vm').Script)(script);

const main = html.slice(html.indexOf('<main'), html.indexOf('</main>'));
assert.match(main, /<div id="featurePanels"[^>]*><\/div>/,
             'feature panels start empty and are generated after capabilities load');
assert.match(main, /<div id="featurePanels" class="hidden"><\/div>/,
             'empty H4 controls stay hidden until capabilities advertise a feature');
assert.match(main, /id="serialTest"[^>]*>Test H4 serial link/,
             'H4 serial link test is available even when capabilities are unavailable');
assert.match(script, /async function testSerialLink\(\)[\s\S]*?command: 'version'[\s\S]*?10000/,
             'the serial test sends a safe version request with a bounded client timeout');
assert.match(script, /serialTest[\s\S]*?withBusy\(testSerialLink, 'device'\)/,
             'the serial test uses the serialized H4 busy group');
assert.doesNotMatch(main, /data-capability=/,
                    'feature panels are not pre-rendered as static sections');
for (const feature of ['scan', 'tune', 'calibration', 'cable', 'coax', 'results'])
  assert.match(main, new RegExp(`<template id="capability-${feature}">`),
               `${feature} panel is a template, not initially rendered UI`);

const connectStart = script.indexOf('async function connect()');
const connectEnd = script.indexOf('\n    function renderWifiStatus', connectStart);
assert.ok(connectStart >= 0 && connectEnd > connectStart, 'connect flow exists');
const connectFlow = script.slice(connectStart, connectEnd);
assert.match(connectFlow, /setAuthenticatedContent\(true\)/,
             'authenticated app is revealed without waiting for STM32');
assert.match(connectFlow, /wifiPanel[\s\S]*?classList\.remove\('hidden'\)/,
             'Wi-Fi panel is revealed immediately after login');
assert.doesNotMatch(connectFlow, /await\s+(?:loadCapabilities|api\(['"]\/api\/v1\/capabilities)/,
                    'connect flow never waits for the STM32 capabilities query');
assert.match(connectFlow, /loadCapabilities\(/,
             'STM32 feature loading starts independently');
assert.match(script, /function renderCapabilityPanels\(/,
             'feature panels are rendered from the received capability list');
assert.match(script, /AbortController/,
             'REST requests have a client-side timeout so a stalled request cannot hang the page');
assert.match(script, /CAPABILITY_REQUEST_TIMEOUT_MS = 3000/,
             'capabilities requests have a short deadline');
assert.match(script, /busyGroupSelectors[\s\S]*?wifi: '#wifiPanel \.action-button'[\s\S]*?device:/,
             'Wi-Fi and H4 actions use independent busy groups');
assert.match(script, /withBusy\(scanWifiNetworks, 'wifi'\)/,
             'Wi-Fi scan only disables Wi-Fi actions');
assert.match(script, /h4Api\('\/api\/v1\/scan'[\s\S]*?requestTimeout/,
             'long scans have a longer request deadline than quick Wi-Fi/capabilities calls');
assert.match(script, /while \(result\.state === 'loading' && Date\.now\(\) - started < 10000\)/,
             'capability polling has a bounded wait');
assert.match(script, /Check that the NanoVNA-H4 is running[\s\S]*?UART TX\/RX[\s\S]*?common ground/i,
             'STM32 communication error explains firmware and physical UART checks');

const h4Main = fs.readFileSync('main.c', 'utf8');
const commandTableStart = h4Main.indexOf('static const VNAShellCommand commands[]');
const commandTableEnd = h4Main.indexOf('{NULL', commandTableStart);
assert.match(h4Main.slice(commandTableStart, commandTableEnd),
             /\{"dtapi"\s*,\s*cmd_dtapi\s*,\s*CMD_WAIT_MUTEX\s*\|\s*CMD_BREAK_SWEEP\}/,
             'H4 DipStick API commands are serialized with the sweep/UI thread');
assert.doesNotMatch(h4Main, /bool caps_query\s*=/,
                    'capabilities do not bypass the synchronized H4 command path');

const server = fs.readFileSync('esp32/main/web_server.c', 'utf8');
assert.match(server, /Settings > Serial > Serial[\s\S]*?38400 baud/i,
             'STM32 timeout diagnostic explains the required H4 console mode and baud rate');
const startFunction = server.slice(server.indexOf('esp_err_t web_server_start(void)'));
assert.doesNotMatch(startFunction.slice(0, startFunction.indexOf('const httpd_uri_t routes')),
                    /dipstick_service_capabilities\(/,
                    'HTTP server starts without synchronously waiting for STM32');
const handlerStart = server.indexOf('static esp_err_t capabilities_handler(');
const handlerEnd = server.indexOf('\nstatic esp_err_t scan_handler', handlerStart);
const handler = server.slice(handlerStart, handlerEnd);
assert.match(handler, /schedule_capabilities_refresh\(/,
             'capabilities HTTP handler schedules background UART work');
assert.doesNotMatch(handler, /dipstick_service_capabilities\(/,
                    'capabilities HTTP handler does not block on UART');
assert.match(server, /httpd_req_async_handler_begin\(request, &work->request\)/,
             'slow H4 handlers are moved out of the HTTP server task');
assert.match(server, /xTaskCreate\(h4_async_request_task/,
             'H4 requests execute in a dedicated worker task');
assert.match(server, /httpd_req_async_handler_complete\(work->request\)/,
             'asynchronous requests complete through the ESP-IDF HTTP server API');
for (const endpoint of ['scan', 'tune', 'calibration', 'cable', 'coax', 'results', 'command']) {
  const route = new RegExp(`\\.uri = "/api/v1/${endpoint}"[\\s\\S]{0,160}?\\.handler = async_h4_handler`);
  assert.match(server, route, `${endpoint} H4 endpoint uses asynchronous dispatch`);
}
assert.match(server, /\.uri = "\/api\/v1\/wifi\/scan"[\s\S]{0,100}?\.handler = wifi_scan_handler/,
             'Wi-Fi scan endpoint remains directly serviceable during H4 work');

const uartBridge = fs.readFileSync('esp32/main/uart_bridge.c', 'utf8');
assert.match(uartBridge, /xQueueCreate\(4, sizeof\(uart_command_request_t \*\)\)/,
             'UART commands are serialized through a request queue');
assert.match(uartBridge, /xTaskCreatePinnedToCore\(uart_worker_task/,
             'UART I/O runs in its own pinned worker task');
assert.match(uartBridge, /SOC_CPU_CORES_NUM > 1 \? 1 : 0/,
             'the UART worker uses core 1 when present and core 0 on single-core chips');
const commandStart = uartBridge.indexOf('esp_err_t uart_bridge_command(');
const commandFunction = uartBridge.slice(commandStart);
assert.match(commandFunction, /xQueueSend\(command_queue/,
             'callers submit UART requests to the worker queue');
assert.doesNotMatch(commandFunction, /uart_(?:read|write)_bytes\(/,
                    'caller tasks never perform serial I/O directly');

const renderStart = script.indexOf('function renderCapabilityPanels(');
const renderEnd = script.indexOf('\n    function showCapabilitiesError', renderStart);
const renderer = script.slice(renderStart, renderEnd);
const rendered = [];
const featurePanelClasses = new Set(['hidden']);
const featurePanels = {
  replaceChildren() { rendered.length = 0; },
  append(panel) { rendered.push(panel); },
  classList: {
    add(name) { featurePanelClasses.add(name); },
    remove(name) { featurePanelClasses.delete(name); }
  }
};
const templates = new Map(['scan', 'tune', 'calibration', 'cable', 'coax', 'results'].map(feature => [
  `capability-${feature}`,
  {content: {cloneNode: () => ({feature})}}
]));
const context = {
  $: id => id === 'featurePanels' ? featurePanels : templates.get(id),
  document: {
    createElement() {
      return {
        className: '',
        children: [],
        append(panel) { this.children.push(panel); }
      };
    }
  }
};
const renderPanels = new (require('node:vm').Script)(
  `${renderer}; renderCapabilityPanels(source);`);
const count = renderPanels.runInNewContext({
  ...context,
  capabilityPanelFeatures: ['scan', 'tune', 'calibration', 'cable', 'coax', 'results'],
  source: {features: {scan: true, tune: false, calibration: false, cable: true}}
});
assert.equal(count, 2, 'only advertised supported functions are rendered');
assert.deepEqual(rendered[0], {feature: 'scan'}, 'scan UI is created from its advertised feature');
assert.equal(rendered[1].className, 'grid');
assert.equal(rendered[1].children.length, 1,
             'unadvertised tune/calibration controls are not created');
assert.equal(rendered[1].children[0].feature, 'cable',
             'only the advertised cable panel is created in the feature grid');
assert.equal(featurePanelClasses.has('hidden'), false,
             'the feature container appears when STM32 advertises functions');
const emptyCount = renderPanels.runInNewContext({
  ...context,
  capabilityPanelFeatures: ['scan', 'tune', 'calibration', 'cable', 'coax', 'results'],
  source: {features: {scan: false, tune: false, calibration: false, cable: false, coax: false, results: false}}
});
assert.equal(emptyCount, 0, 'an empty capability list creates no feature panels');
assert.equal(featurePanelClasses.has('hidden'), true,
             'the empty feature container remains hidden');
assert.equal(rendered.length, 0, 'a reload/error clears stale feature panels');

async function verifyIndependentBusyGroups() {
  const wifiButton = {disabled: false};
  const h4Button = {disabled: false};
  const busyFunctionStart = script.indexOf('async function withBusy(');
  const busyFunctionEnd = script.indexOf('\n\n    async function fetchWithTimeout', busyFunctionStart);
  const busyFunction = script.slice(busyFunctionStart, busyFunctionEnd);
  const selectors = script.match(/const busyGroupSelectors = \{[\s\S]*?\n    \};/)?.[0];
  assert.ok(selectors && busyFunction, 'busy-group helpers exist');
  const testContext = {
    busyGroups: new Set(),
    document: {
      body: {setAttribute() {}, removeAttribute() {}},
      querySelectorAll(selector) {
        if (selector === '#wifiPanel .action-button') return [wifiButton];
        if (selector.startsWith('#capabilityRetry')) return [h4Button];
        return [];
      }
    },
    notice() {},
    renderCalibration() {},
    wifiConfigured: false,
    $: () => ({disabled: false})
  };
  const runner = new (require('node:vm').Script)(
    `${selectors}\n${busyFunction}\nwithBusy(() => new Promise(resolve => { globalThis.finishBusy = resolve; }), 'device')`
  );
  const operation = runner.runInNewContext(testContext);
  await Promise.resolve();
  assert.equal(h4Button.disabled, true, 'an H4 operation disables H4 controls');
  assert.equal(wifiButton.disabled, false, 'an H4 operation leaves Wi-Fi controls enabled');
  testContext.finishBusy();
  await operation;
  assert.equal(h4Button.disabled, false, 'H4 controls are re-enabled after completion');
}

const ids = Array.from(html.matchAll(/\bid="([^"]+)"/g), match => match[1]);
assert.equal(ids.length, new Set(ids).size, 'template and active-control IDs are unique');

verifyIndependentBusyGroups().then(() => {
  console.log('WebGUI dynamic capabilities and Wi-Fi independence tests passed');
}).catch(error => {
  console.error(error);
  process.exitCode = 1;
});