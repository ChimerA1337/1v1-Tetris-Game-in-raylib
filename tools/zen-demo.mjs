// W-313: a fixed-step capture of Jiawei's Zen vs a Lisa bot, for comparing
// the Classic and Ink Zen styles side by side. Headless Chrome, muted.
//
//   node tools/zen-demo.mjs --style ink|classic --out <frames dir> [--web web/out]
//
// The page's clock is virtual: performance.now, Date.now and
// requestAnimationFrame are replaced before the game loads, so the game only
// moves when this script steps it. raylib's frame limiter then waits out each
// frame on that clock, so every frame is exactly 1/60 s of game time (the
// scenario pins the frame rate to 60) and time(NULL), which seeds the pieces,
// is the same on every run. Two frames are stepped per captured PNG: 30 fps
// at true speed. The same scenario in either style gives the same game, frame
// for frame (the board hashes are printed at the end to show it).
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, extname, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const args = Object.fromEntries(process.argv.slice(2).reduce((a, v, i, all) => (v.startsWith('--') ? [...a, [v.slice(2), all[i + 1]]] : a), []));
const STYLE = args.style === 'classic' ? 'classic' : 'ink';
const OUT = resolve(args.out || `zen-demo-${STYLE}`);
const WEB = resolve(args.web || join(dirname(fileURLToPath(import.meta.url)), '..', 'web', 'out'));
const PPS = args.pps || '2.6';
mkdirSync(OUT, { recursive: true });
const sleep = ms => new Promise(r => setTimeout(r, ms));
const MIME = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.data': 'application/octet-stream' };
const server = await new Promise(r => {
  const s = createServer((req, res) => {
    let p = decodeURIComponent(req.url.split('?')[0]);
    if (p === '/') p = '/tetorisu.html';
    try { const b = readFileSync(join(WEB, p)); res.writeHead(200, { 'Content-Type': MIME[extname(p)] || 'application/octet-stream' }); res.end(b); }
    catch { res.writeHead(404); res.end(); }
  });
  s.listen(0, '127.0.0.1', () => r(s));
});
const dataDir = mkdtempSync(join(tmpdir(), 'zendemo-'));
const env = { ...process.env }; delete env.LD_LIBRARY_PATH;
const proc = spawn(process.env.CHROME || 'google-chrome', ['--headless=new', '--mute-audio', '--use-gl=angle', '--use-angle=swiftshader',
  `--user-data-dir=${dataDir}`, '--remote-debugging-port=0', '--no-first-run', '--no-default-browser-check',
  '--disable-background-timer-throttling', '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows',
  '--disable-extensions', '--window-size=1600,900', 'about:blank'], { env, detached: true, stdio: ['ignore', 'ignore', 'pipe'] });
const cleanup = () => { try { process.kill(-proc.pid, 'SIGKILL'); } catch {} try { rmSync(dataDir, { recursive: true, force: true }); } catch {} server.close(); };
process.on('exit', cleanup);
const wsUrl = await new Promise((res, rej) => { let buf = ''; const to = setTimeout(() => rej(new Error('no chrome')), 20000);
  proc.stderr.on('data', d => { buf += d; const m = buf.match(/DevTools listening on (ws:\/\/\S+)/); if (m) { clearTimeout(to); res(m[1]); } }); });
const port = new URL(wsUrl).port;
const page = (await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()).find(t => t.type === 'page');
const ws = new WebSocket(page.webSocketDebuggerUrl);
await new Promise(r => ws.onopen = r);
let id = 0; const pend = new Map();
ws.onmessage = ev => { const m = JSON.parse(ev.data); if (m.id && pend.has(m.id)) { const p = pend.get(m.id); pend.delete(m.id); m.error ? p.j(new Error(m.error.message)) : p.r(m.result); }
  else if (m.method === 'Runtime.consoleAPICalled') { const t = m.params.args.map(a => a.value ?? a.description ?? '').join(' '); if (/error|abort/i.test(t)) console.log('[page]', t.slice(0, 200)); } };
const send = (method, params = {}) => new Promise((r, j) => { const i = ++id; pend.set(i, { r, j }); ws.send(JSON.stringify({ id: i, method, params })); });
const ev = async e => { const r = await send('Runtime.evaluate', { expression: e, returnByValue: true, awaitPromise: true }); if (r.exceptionDetails) throw new Error(JSON.stringify(r.exceptionDetails).slice(0, 300)); return r.result.value; };

// the virtual clock, installed before any page script runs
const CLOCK = `(() => {
  let vt = 0;
  const EPOCH = 1767225600000;              // a fixed date: the same seed every run
  performance.now = () => (vt += 0.002);    // a tick per read, so busy-waits finish
  Date.now = () => EPOCH + Math.floor(vt);
  const q = [];
  let ids = 0;
  window.requestAnimationFrame = cb => { q.push(cb); return ++ids; };
  window.cancelAnimationFrame = () => {};
  window.__vstep = n => { for (let i = 0; i < n; i++) { const cbs = q.splice(0); for (const cb of cbs) cb(vt); } return vt; };
  window.__vready = () => q.length > 0;
})();`;
await send('Runtime.enable'); await send('Page.enable');
await send('Page.addScriptToEvaluateOnNewDocument', { source: CLOCK });
await send('Emulation.setDeviceMetricsOverride', { width: 1600, height: 900, deviceScaleFactor: 1, mobile: false });
await send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/?autoplay=${PPS}` });

const step = async n => ev(`window.__vstep(${n})`);
const state = async () => { try { const s = await ev(`(()=>{try{return Module.ccall('tetorisuTestState','string',[],[])}catch(e){return null}})()`); return s ? JSON.parse(s) : null; } catch { return null; } };
const call = (fn, ...a) => ev(`Module.ccall('${fn}', null, [${a.map(() => "'number'").join(',')}], [${a.join(',')}])`);
// steps the game a frame at a time until pred holds
const until = async (pred, maxFrames, label) => {
  let s = null;
  for (let f = 0; f < maxFrames; f++) {
    s = await state();
    if (s && pred(s)) return s;
    if (await ev('window.__vready && window.__vready()')) await step(1); else await sleep(50);
  }
  throw new Error('timeout ' + label + ' ' + JSON.stringify(s && { ...s, targets: undefined }).slice(0, 300));
};
const clickAt = async (x, y) => {
  const [px, py] = await ev(`(()=>{const r=document.getElementById('canvas').getBoundingClientRect();return [r.x+${x}*r.width/1600,r.y+${y}*r.height/900]})()`);
  await send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: px, y: py }); await sleep(30); await step(3);
  await send('Input.dispatchMouseEvent', { type: 'mousePressed', x: px, y: py, button: 'left', clickCount: 1 });
  await sleep(120); await step(8);
  await send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: px, y: py, button: 'left', clickCount: 1 }); await sleep(30); await step(4);
};
const click = async t => { const s = await until(s => s.targets && s.targets[t], 600, t); const [x, y, w, h] = s.targets[t]; await clickAt(x + w / 2, y + h / 2); };

await until(s => s.menu === 0, 3000, 'main menu');
await step(10);
await call('tetorisuTestZen', STYLE === 'ink' ? 7 : 6);
await click('solo'); await until(s => s.targets && s.targets.vsBot, 600, 'solo');
await click('vsBot'); await until(s => s.targets && s.targets.start, 600, 'bot menu');
await click('preset1');   // LST Stacker: a Lisa bot
await click('start'); await until(s => s.targets && s.targets.charJiawei, 600, 'chars');
await click('charJiawei');
await click('play');
await until(s => s.countdown !== undefined && s.countdown > 0, 600, 'match');
await call('tetorisuTestFx', 0);    // graphics preset High
await call('tetorisuTestZen', 8);   // at 60 Hz
await call('tetorisuTestZen', STYLE === 'ink' ? 7 : 6);
await until(s => s.countdown <= 0, 600, 'countdown');
await call('tetorisuTestZen', 4);   // a ragged stack to burst
await step(60);                     // a second of play before the camera rolls

// the scenario, in captured frames (30 fps): activation, banking past the tier, release
const SECONDS = 9.0;
const cues = new Map([
  [24, ['tetorisuTestZen', 1]],     // 0.8 s: Zen
  [54, ['tetorisuTestZen', 3]],     // 1.8 s: a line
  [75, ['tetorisuTestZen', 3]],     // 2.5 s
  [96, ['tetorisuTestZen', 3]],     // 3.2 s
  [120, ['tetorisuTestZen', 5]],    // 4.0 s: up to the 8-line tier
  [150, ['tetorisuTestZen', 3]],    // 5.0 s: past it
  [168, ['tetorisuTestZen', 3]],    // 5.6 s
  [189, ['tetorisuTestZen', 2]],    // 6.3 s: release
]);
const total = Math.round(SECONDS * 30);
const log = [];
for (let f = 0; f < total; f++) {
  if (cues.has(f)) { const [fn, a] = cues.get(f); await call(fn, a); }
  await step(2);
  const r = await send('Page.captureScreenshot', { format: 'png' });
  writeFileSync(join(OUT, `f${String(f).padStart(4, '0')}.png`), Buffer.from(r.data, 'base64'));
  if (f % 15 === 0 || cues.has(f)) {
    const s = await state();
    const line = `f${f} t=${(f / 30).toFixed(2)} zen=${JSON.stringify({ a: s.zen.active, l: s.zen.lines, r: s.zen.released, s: s.zen.releaseSent })} L=${s.leftHash}`;
    log.push(line); console.log(line);
  }
}
const end = await state();
console.log('end', STYLE, 'frame', end.frame, 'leftHash', end.leftHash, 'pieces', end.pieces, 'sent', end.linesSent);
writeFileSync(join(OUT, 'log.txt'), log.join('\n') + `\nend ${STYLE} frame ${end.frame} leftHash ${end.leftHash} pieces ${end.pieces} sent ${end.linesSent}\n`);
cleanup();
process.exit(0);
