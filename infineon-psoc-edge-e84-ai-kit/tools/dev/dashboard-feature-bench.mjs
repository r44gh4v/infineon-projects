import assert from 'node:assert/strict';
import { setTimeout as delay } from 'node:timers/promises';
import { writeFile } from 'node:fs/promises';

const [target] = (await (await fetch('http://127.0.0.1:9377/json/list')).json())
  .filter(page => page.type === 'page');
const ws = new WebSocket(target.webSocketDebuggerUrl);
await new Promise((resolve, reject) => {
  ws.addEventListener('open', resolve, {once: true});
  ws.addEventListener('error', reject, {once: true});
});
let id = 0;
const pending = new Map();
ws.addEventListener('message', ({data}) => {
  const reply = JSON.parse(data);
  if (!pending.has(reply.id)) return;
  const {resolve, reject} = pending.get(reply.id);
  pending.delete(reply.id);
  if (reply.error) reject(Error(reply.error.message));
  else resolve(reply.result);
});
function send(method, params = {}) {
  return new Promise((resolve, reject) => {
    pending.set(++id, {resolve, reject});
    ws.send(JSON.stringify({id, method, params}));
  });
}
async function evaluate(expression, userGesture = false) {
  const r = await send('Runtime.evaluate', {expression, userGesture, awaitPromise: true, returnByValue: true});
  if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text);
  return r.result.value;
}
async function waitFor(read, label, timeout = 8000) {
  for (let end = Date.now() + timeout; Date.now() < end;) {
    const value = await read();
    if (value) return value;
    await delay(150);
  }
  throw Error('Timed out: ' + label);
}
const el = id => 'document.getElementById(' + JSON.stringify(id) + ')';
const read = id => evaluate(el(id) + '.textContent');
const click = id => evaluate(el(id) + '.click()', true);
const log = () => read('log');
const mode = process.argv[3] || 'shell';
const deadline = setTimeout(() => process.exit(2), 58000);
try {
  const errors = [];
  await send('Runtime.enable');
  ws.addEventListener('message', ({data}) => {
    const event = JSON.parse(data);
    if (event.method === 'Runtime.exceptionThrown') errors.push(event.params.exceptionDetails.exception?.description);
  });
  await send('Page.navigate', {url: 'http://127.0.0.1:8485/dashboard.html'});
  const wanted = process.argv[2] || 'COM9';
  await waitFor(() => evaluate('Array.from(document.querySelector("#board").options).some(o => o.textContent.startsWith(' + JSON.stringify(wanted + ' ') + '))'), 'loopback port picker');
  if (mode === 'shell') {
    await send('Emulation.setDeviceMetricsOverride', {width:1440,height:1000,deviceScaleFactor:1,mobile:false});
    await click('preview');
    await waitFor(() => evaluate('previewing && radarHistory.length > 3 && packets.length > 20'), 'simulated readings');
    const hasPixels = id => evaluate('Array.from($(' + JSON.stringify(id) + ').getContext("2d").getImageData(0,0,$(' + JSON.stringify(id) + ').width,$(' + JSON.stringify(id) + ').height).data).some((v,i) => i % 4 === 3 && v > 0)');
    assert.ok(await hasPixels('radarGrid'));
    assert.ok(await hasPixels('motionVisual'));
    assert.ok(await evaluate('document.querySelectorAll("[data-charts] canvas").length >= 20'));
    await writeFile('logs/dashboard-visual-preview.png', Buffer.from((await send('Page.captureScreenshot',{format:'png'})).data,'base64'));
    await send('Emulation.setDeviceMetricsOverride', {width:390,height:844,deviceScaleFactor:1,mobile:true});
    assert.ok(await evaluate('document.documentElement.scrollWidth <= innerWidth'));
    await evaluate('$("displayView").value="plots"; $("displayView").dispatchEvent(new Event("change"))');
    assert.equal(await evaluate('getComputedStyle($("motionVisual").parentElement).display'), 'none');
    await evaluate('$("displayView").value="both"; $("displayView").dispatchEvent(new Event("change"))');
    await click('preview');
    await send('Emulation.clearDeviceMetricsOverride');
    await evaluate('$("mode").value="media"; $("mode").dispatchEvent(new Event("change"))');
    try {
      await evaluate('toggleMedia("video")', true);
      await waitFor(() => evaluate('Boolean($("cameraVideo").srcObject) && $("cameraVideo").videoWidth > 0'), 'simulated USB video', 5500);
      await evaluate('toggleMedia("audio")', true);
      await waitFor(() => evaluate('Boolean(mediaInputs.audio.analyser)'), 'simulated USB audio', 5500);
      assert.equal(await evaluate('mediaInputs.audio.wave.length'), 1024);
      console.log('Isolated USB media passed.');
    } catch (error) {
      console.log(error.message, 'camera:', await read('cameraState'), 'audio:', await read('audioState'),
        await evaluate('({mode:$("mode").value, context:navigator.mediaDevices != null, videoState:$("cameraVideo").readyState, hasStream:Boolean($("cameraVideo").srcObject)})'), errors);
    } finally {
      await evaluate('$("mode").value="shell"; $("mode").dispatchEvent(new Event("change"))');
      assert.ok(await evaluate('!mediaInputs.audio.stream && !mediaInputs.video.stream'));
    }
    console.log('Preview, radar and motion canvases, mobile width and view switch passed.');
  }
  await evaluate(el('mode') + '.value = ' + JSON.stringify(mode) + '; ' + el('mode') + '.dispatchEvent(new Event("change"))');
  await click('connect');
  await waitFor(async () => (await read('connect')) === 'Disconnect', 'serial connection');
  if (mode === 'wifi') {
    await waitFor(() => evaluate('document.querySelectorAll("#wifiRows tr").length > 0'), 'live access points', 35000);
    const count = await evaluate('document.querySelectorAll("#wifiRows tr").length');
    assert.equal(await evaluate('document.querySelector("#wifiRows tr").cells.length'), 5);
    console.log('Wi-Fi profile parsed live rows, observed at least ' + count + ' access points.');
  } else if (mode === 'ble') {
    await waitFor(async () => /Advertisement State Change|Local Bluetooth Address/.test(await read('bleUartStatus')), 'BLE UART advertisement', 25000);
    console.log('BLE profile parsed real UART advertisement messages.');
    if (process.env.E84_BROWSER_BLE) {
      assert.equal(await evaluate('Boolean(navigator.bluetooth)'), true, 'Chromium exposes Web Bluetooth');
      await send('DeviceAccess.enable');
      let choice;
      ws.addEventListener('message', ({data}) => {
        const e = JSON.parse(data);
        if (e.method !== 'DeviceAccess.deviceRequestPrompted') return;
        const target = e.params.devices.find(dev => dev.name === 'Find Me Target');
        if (target) choice = {id:e.params.id, deviceId:target.id};
      });
      await click('blePair');
      await waitFor(async () => choice, 'only the owned BLE kit is advertising Find Me Target', 17000);
      await send('DeviceAccess.selectPrompt', choice);
      await waitFor(async () => /Connected to Find Me Target/.test(await read('bleGattStatus')), 'browser GATT connection');
      await evaluate('Array.from(document.querySelectorAll("[data-alert]"))[1].click()', true);
      await waitFor(async () => /Alert Level\s*=\s*1/.test(await read('bleUartStatus')), 'browser write 1');
      await evaluate('Array.from(document.querySelectorAll("[data-alert]"))[0].click()', true);
      await waitFor(async () => /Alert Level\s*=\s*0/.test(await read('bleUartStatus')), 'browser write 0');
      await click('bleDisconnect');
      console.log('Browser Bluetooth chooser, connect and real GATT writes 1 and 0 passed.');
    }
  } else if (mode === 'ml') {
    await waitFor(() => evaluate('Number(document.querySelector("#mlCpu td").textContent) > 0 && Number(document.querySelector("#mlNpu td").textContent) > 0'), 'positive CPU and NPU cycles', 33000);
    await waitFor(async () => /PASS/.test(await read('mlStatus')), 'model regression passes', 9000);
    console.log('CPU ' + (await read('mlCpu')).trim().replace(/\s+/g, ' '));
    console.log('NPU ' + (await read('mlNpu')).trim().replace(/\s+/g, ' '));
    console.log(await read('mlStatus'));
  } else if (mode === 'gesture') {
    await waitFor(() => evaluate('gestureCount >= 10 && document.querySelectorAll("#gestureScores tr").length >= 2'), 'live scores and labels', 25000);
    const before = await evaluate('gestureCount');
    await delay(15000);
    const delta = await evaluate('gestureCount') - before;
    assert.ok(delta > 45, 'radar gesture count continued');
    console.log('Radar gestures: ' + delta + ' live classifications in the 15 s observation window.');
  } else if (mode === 'console') {
    await evaluate('$("cmd").value = "ping"');
    await click('send');
    await waitFor(async () => /"pong"/.test(await log()), 'raw UART command round trip');
    console.log('Raw UART profile displayed an unparsed application reply.');
  } else {
    await waitFor(async () => /e84-shell 0\.6\.0/.test(await read('fw')), 'firmware name');
    for (const id of ['temp','rh','press','ax','gx','mic0','mic1','mx']) {
      await waitFor(async () => /^-?\d/.test(await read(id)), id + ' sensors');
    }
    await click('boardInfo');
    await waitFor(async () => /2 mic channels/.test(await read('boardDetails')), 'workbench status');
    await click('scanI2c');
    await waitFor(async () => /0x18, 0x44, 0x68, 0x77/.test(await read('i2cResults')), 'I2C scan');
    await click('readI2c');
    await waitFor(async () => /0x68 register 0x00.*24/.test(await read('registerResults')), 'BMI270 register');
    await click('magStatus');
    await waitFor(async () => /BMM350 ready/.test(await read('magDetails')), 'magnetometer status');
    await click('radarOn');
    await waitFor(() => evaluate('radarLive && profile?.static.length === 64'), 'live radar profile');
    await click('radarApply');
    await waitFor(() => evaluate('!panelBusy'), 'radar settings');
    await click('radarOff');
    await waitFor(async () => /Radar stopped/.test(await read('radarDetails')), 'radar stopped');
    await click('record');
    await waitFor(() => evaluate('captured.length >= 10'), 'recording');
    await click('record');
    await waitFor(() => evaluate('!document.querySelector("#export").disabled'), 'ready for export');
    await click('streamToggle');
    await waitFor(() => evaluate('!streamEnabled && !panelBusy'), 'paused');
    const count = await evaluate('nSamples = 0; captured = []; recording = true; captured.length');
    assert.equal(count, 0);
    await click('sampleOnce');
    await waitFor(() => evaluate('captured.length === 1 && !panelBusy'), 'single reading while paused');
    assert.equal(await evaluate('captured.length'), 1);
    await click('streamToggle');
    await waitFor(() => evaluate('streamEnabled && !panelBusy'), 'resumed');
    for (const baud of [1000000, 2000000]) {
      await evaluate(el('baud') + '.value = ' + JSON.stringify(String(baud)) + '; ' + el('baud') + '.dispatchEvent(new Event("change"))');
      await waitFor(async () => new RegExp('^[1-9].*@ ' + baud + '$').test(await read('lps')), 'stream at ' + baud, 12000);
    }
    const countLed = () => evaluate('($("log").textContent.match(/"cmd":"led"/g) || []).length');
    const beforeLed = await countLed();
    await click('led1');
    await waitFor(async () => await countLed() > beforeLed, 'LED acknowledged');
    await click('led1');
    await waitFor(async () => await countLed() > beforeLed + 1, 'LED restored');
    await evaluate('document.querySelector("#rgb [title=red]").click()');
    await waitFor(async () => (await log()).includes('"cmd":"rgb"'), 'RGB acknowledged');
    await evaluate('document.querySelector("#rgb [title=off]").click()');
    console.log('Sensor profile checked live telemetry, workbench, I2C register, compass, radar, capture, pause/sample, 1M/2M and LEDs.');
  }
  await click('connect');
  await waitFor(async () => (await read('connect')) === 'Connect', 'normal disconnect');
  assert.deepEqual(errors, []);
} catch (e) {
  if (mode === 'shell' || mode === 'ml') console.error((await log()).slice(-1800));
  throw e;
} finally {
  if (await evaluate('Boolean(port)').catch(() => false)) {
    await click('connect').catch(() => {});
    await waitFor(async () => (await read('connect')) === 'Connect', 'cleanup', 5000).catch(() => {});
  }
  clearTimeout(deadline);
  ws.close();
}





