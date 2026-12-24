import assert from 'node:assert/strict';
import { setTimeout as delay } from 'node:timers/promises';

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
const deadline = setTimeout(() => process.exit(2), 55000);
try {
  await send('Page.navigate', {url: 'http://127.0.0.1:8485/dashboard.html'});
  const wanted = process.argv[2] || 'COM9';
  await waitFor(() => evaluate('Array.from(document.querySelector("#board").options).some(o => o.textContent.startsWith(' + JSON.stringify(wanted + ' ') + '))'), 'loopback port picker');
  await evaluate('document.querySelector("#board").value = Array.from(document.querySelector("#board").options).find(o => o.textContent.startsWith(' + JSON.stringify(wanted + ' ') + ')).value');
  await click('connect');
  console.log(await waitFor(async () => /e84-shell 0\.5\.1/.test(await read('fw')) && read('fw'), 'firmware response'));
  for (const baud of [115200, 1000000, 2000000]) {
    await evaluate(el('baud') + '.value = ' + JSON.stringify(String(baud)) + '; ' +
      el('baud') + '.dispatchEvent(new Event("change"))');
    console.log(await waitFor(async () => {
      const rate = await read('lps');
      return /^[1-9]/.test(rate) && rate.endsWith('@ ' + baud) && rate;
    }, 'live stream at '+ baud, 12000));
  }
  await click('led1');
  console.log(await waitFor(async () => (await log()).includes('"cmd":"led"') && 'LED command acknowledged', 'LED response'));
  await click('led1');
  await click('connect');
  await waitFor(async () => (await read('connect')) === 'Connect', 'disconnect');
  await click('connect');
  await waitFor(async () => /^Disconnect$/.test(await read('connect')), 'reconnect');
  await click('connect');
  await waitFor(async () => (await read('connect')) === 'Connect', 'second disconnect');
  console.log('Dashboard hardware test passed');
} finally {
  console.log(await log().catch(() => 'Page log unavailable'));
  clearTimeout(deadline);
  ws.close();
}
