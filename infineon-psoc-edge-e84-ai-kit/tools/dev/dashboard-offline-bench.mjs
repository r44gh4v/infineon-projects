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

const errors = [];
const deadline = setTimeout(() => process.exit(2), 65000);
try {
  await send('Runtime.enable');
  ws.addEventListener('message', ({data}) => {
    const e = JSON.parse(data);
    if (e.method === 'Runtime.exceptionThrown') errors.push(e.params.exceptionDetails.exception?.description);
  });
  await send('Emulation.setDeviceMetricsOverride', {width:1440,height:900,deviceScaleFactor:1,mobile:false});
  await send('Page.navigate', {url:'http://127.0.0.1:8485/dashboard.html'});
  await waitFor(() => evaluate('window.echarts?.version === "6.1.0" && typeof selectView === "function"'), 'local chart library');
  assert.equal(await read('connectionLabel'),'Disconnected');
  await click('preview');
  await waitFor(() => evaluate('telemetry.samples.length > 250 && echarts.getInstanceByDom($("overviewMotion"))?.getOption().series[0].data.length > 250'), 'dashboard demo');
  assert.ok(await evaluate('document.querySelector(".connection-bar").offsetHeight <= 62'));
  assert.equal(await evaluate('getComputedStyle(document.body).backgroundColor'),'rgb(16, 16, 16)');
  await writeFile('logs/dashboard-overview-v2.png', Buffer.from((await send('Page.captureScreenshot',{format:'png'})).data,'base64'));
  await click('tab-radar');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("radarGrid"))?.getOption().series[0].data.length > 200'), 'distance matrix');
  assert.ok(await evaluate('echarts.getInstanceByDom($("radarGrid")).getOption().xAxis[0].data.length < 64'));
  assert.ok(await evaluate('Array.from(document.querySelectorAll("[data-view-panel]")).filter(n=>!n.hidden).length === 1'));
  await writeFile('logs/dashboard-radar-v2.png', Buffer.from((await send('Page.captureScreenshot',{format:'png'})).data,'base64'));
  await evaluate('$("radarZoom").value="full"; $("radarZoom").dispatchEvent(new Event("change")); $("radarLayer").value="static"; $("radarLayer").dispatchEvent(new Event("change"))');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("radarGrid")).getOption().xAxis[0].data.length === 64'), 'full radar extent');
  await evaluate('$("radarZoom").value="8"; $("radarView").value="rings"; $("radarView").dispatchEvent(new Event("change"));');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("radarGrid")).getOption().series[0]?.type === "pie"'), 'distance rings');
  assert.equal(await evaluate('echarts.getInstanceByDom($("radarGrid")).getOption().series.length'),8);
  await writeFile('logs/dashboard-radar-rings.png', Buffer.from((await send('Page.captureScreenshot',{format:'png'})).data,'base64'));
  await evaluate('$("radarView").value="path"; $("radarView").dispatchEvent(new Event("change"));');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("radarGrid")).getOption().series.some(s=>s.id==="present" && s.type==="scatter" && s.data.length>0)'), 'motion peak history');
  assert.ok(await evaluate('$("radarLayer").disabled'));
  await writeFile('logs/dashboard-radar-path.png', Buffer.from((await send('Page.captureScreenshot',{format:'png'})).data,'base64'));
  await evaluate('$("radarView").value="history"; $("radarLayer").value="motion"; $("radarView").dispatchEvent(new Event("change"));');

  for (const name of ['motion','climate','pressure','compass','audio','board','data']) {
    await click('tab-' + name);
    assert.ok(await evaluate('!$("view-' + name + '").hidden'));
    if (name !== 'data') await waitFor(() => evaluate('Array.from($("view-' + name + '").querySelectorAll(".chart-stage")).every(c => Boolean(echarts.getInstanceByDom(c)))'), name + ' charts');
  }
  await click('tab-climate');
  await evaluate('$("tab-climate").dispatchEvent(new KeyboardEvent("keydown",{key:"ArrowRight",bubbles:true}))');
  assert.equal(await evaluate('document.activeElement.id'), 'tab-pressure');
  await send('Emulation.setDeviceMetricsOverride', {width:390,height:844,deviceScaleFactor:1,mobile:true});
  for (const page of ['overview','radar','board','data']) {
    await click('tab-' + page);
    assert.ok(await evaluate('document.documentElement.scrollWidth <= innerWidth'),page + ' mobile overflow');
  }
  await send('Emulation.clearDeviceMetricsOverride');

  // Exercise the actual UART parser with records shaped like the firmware's output.
  await click('preview');
  await evaluate('handleLine(JSON.stringify({t:100,temp:23.2,rh:37.9,rh_age_ms:45,press_hpa:1016.8,press_temp:32.3,alt_m:-29.9,acc:[0,1,9.8],gyr:[0,0,0],mag:[2,3,4],heading:45,mag_temp:20,tilt_ok:true,mag_cal:true}))');
  await evaluate('handleLine(JSON.stringify({t:200,temp:null,rh:null,press_hpa:null,acc:null,gyr:null,mag:null,heading:null,mag_temp:null,tilt_ok:false}))');
  assert.ok(await evaluate('["temp","rh","rh_age_ms","press_hpa","press_temp","alt_m","acc","gyr","mag","heading","mag_cal"].every(k=>telemetry.latest[k]===null)'));
  await evaluate('handleLine(JSON.stringify({t:300,btn:0,led:[0,1],rgb:[0,0,0],presence:true,radar_live:false,range_m:7,snr:9,frames:0}))');
  assert.ok(await evaluate('telemetry.latest.btn===0 && telemetry.latest.led[0]===0 && telemetry.latest.range_m===null && telemetry.latest.snr===null'));
  await evaluate('handleLine(JSON.stringify({t:400,acc:[1,2],gyr:["1",2,3]})); handleLine(JSON.stringify({t:"broken",temp:4}));');
  assert.ok(await evaluate('telemetry.latest.acc===null && telemetry.latest.gyr===null && telemetry.rejected===1'));

  const radarMath = await evaluate('(() => {const a={bin_m:.326,static:[999,4,8],motion:[999,4,8],received:1000},b={...a,received:4000,motion:[999,8,16]}; const r=radarWindow([a,b],"motion",10,8); return [r.reference,r.cells.map(c=>c[1]),r.cells.find(c=>c[0]===2 && c[1]===0)[2]];})()');
  assert.deepEqual(radarMath,[16,[3,3,0,0],0]);

  await click('tab-data');
  await evaluate('(() => {const dt=new DataTransfer(); const data=[{t:100,temp:23.1,host_time:"2026-01-01T00:00:01Z"},{bin_m:.326,static:[0,20,55],motion:[0,3,5],host_time:"2026-01-01T00:00:02Z"}].map(x=>JSON.stringify(x)).join("\\n"); dt.items.add(new File([data],"fixture.jsonl")); const field=$("captureFile"); field.files=dt.files; field.dispatchEvent(new Event("change"));})()');
  await waitFor(() => evaluate('replaying && telemetry.radar.length === 1 && telemetry.samples.length===1'), 'capture import');
  assert.equal(await read('connectionLabel'),'Saved capture');

  await evaluate('$("mode").value="wifi"; $("mode").dispatchEvent(new Event("change")); handleDemoLine("Scanning without filter"); handleDemoLine("1 Workshop-Fi -48 6 a1:b2:c3:d4:e5:f6 WPA2")');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("wifiPlot"))?.getOption().series[0].data.length===1'), 'Wi-Fi scatter');
  await evaluate('$("mode").value="ble"; $("mode").dispatchEvent(new Event("change")); handleDemoLine("Alert Level = 1"); handleDemoLine("Alert Level = 0");');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("blePlot"))?.getOption().series[0].data.length===2'), 'BLE event chart');
  await evaluate('$("mode").value="gesture"; $("mode").dispatchEvent(new Event("change")); handleDemoLine("label:Wave:score: 0.7"); handleDemoLine("Output: Wave");');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("gesturePlot"))?.getOption().series[0].data.length===1'), 'gesture score plot');
  await evaluate('$("mode").value="ml"; $("mode").dispatchEvent(new Event("change")); handleDemoLine("PROFILE_INFO, MTB ML model profile, avg_cpu_cyc= 100, peak_cpu_cyc= 120, peak_cpu_frame= 8, cpu_freq_Mhz= 100");');
  await waitFor(() => evaluate('echarts.getInstanceByDom($("profilerPlot"))?.getOption().series[0].data.length===1'), 'profiler timings');
  await evaluate('$("mode").value="media"; $("mode").dispatchEvent(new Event("change"));');
  await waitFor(() => evaluate('Boolean(echarts.getInstanceByDom($("pcmWave")) && echarts.getInstanceByDom($("pcmSpectrum")))'), 'media view');
  await evaluate('navigator.mediaDevices.getUserMedia = async ({video,audio}) => { if (video) {const canvas=document.createElement("canvas"); canvas.width=160; canvas.height=120; const ctx=canvas.getContext("2d"); ctx.fillStyle="#79d4c1"; ctx.fillRect(0,0,160,120); const stream=canvas.captureStream(15); window.mediaFixtureTimer=setInterval(()=>ctx.fillRect(0,0,160,120),60); return stream; } if(audio){const context=mediaInputs.audio.context; const source=context.createOscillator(); const output=context.createMediaStreamDestination(); source.connect(output); source.start(); return output.stream;} }; void 0');
  await evaluate('toggleMedia("video")', true);
  console.log('Media test camera:', await evaluate('({status:$("cameraState").textContent, visible:!$("cameraVideo").hidden, ready:$("cameraVideo").readyState, track:$("cameraVideo").srcObject?.getVideoTracks()[0]?.readyState})'));
  await waitFor(() => evaluate('$("cameraVideo").videoWidth > 0'), 'fake camera frame');
  await evaluate('toggleMedia("audio")', true);
  console.log('Media test audio:', await read('audioState'));
  await waitFor(() => evaluate('mediaInputs.audio.analyser && echarts.getInstanceByDom($("pcmWave")).getOption().series[0].data.length===1024'), 'fake audio waveform');
  await evaluate('$("mode").value="shell"; $("mode").dispatchEvent(new Event("change"));');
  await evaluate('clearInterval(window.mediaFixtureTimer)');
  assert.ok(await evaluate('!mediaInputs.audio.stream && !mediaInputs.video.stream'));
  assert.deepEqual(errors,[]);
  console.log('Passed: local ECharts, all sensor tabs, keyboard navigation, mobile layout, radar profiles and gaps, JSONL replay, invalid and zero samples, Wi-Fi, BLE, gestures, profiler and fake USB media.');
} finally {
  clearTimeout(deadline);
  ws.close();
}
