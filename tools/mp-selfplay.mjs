#!/usr/bin/env node
// Online self-play through two headless Chrome instances (W-200).
//
//   node tools/mp-selfplay.mjs [--build] [--pps 3] [--out DIR] [--only NAME[,NAME]]
//                              [--round-limit 30] [--explore SECONDS]
//   node tools/mp-selfplay.mjs --only accounts     (one browser, sign-up/login checks)
//
// Serves web/out on 127.0.0.1, opens two headless Chromes (own user-data-dirs,
// muted, SwiftShader GL), takes both through Online -> Play as guest; A hosts,
// B joins with A's lobby code, they pick characters and the game's own bot
// plays each local board (?autoplay=<pps>). Scenarios: a full Bo3 series,
// rematch from the lobby, forfeits by holding R (W-260), Jiawei's Zen seen
// from the other side (W-301), then leaving mid-match from each side. Every step,
// console line and state poll is logged; screenshots go to --out.
// Signalling goes through the public torrent trackers Trystero already uses.
// Exit code 0 only when every check passed.
import { spawn, execFileSync } from 'node:child_process';
import { createServer } from 'node:http';
import { mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync, appendFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, extname, dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const opt = (name, dflt) => {
  const i = args.indexOf('--' + name);
  if (i < 0) return dflt;
  const v = args[i + 1];
  return v === undefined || v.startsWith('--') ? true : v;
};
// Screenshots default to a temp folder so test runs never overwrite design-refs.
const OUT = resolve(opt('out', join(tmpdir(), 'mp-selfplay')));
const PPS = Number(opt('pps', 3));
const ROUND_LIMIT = Number(opt('round-limit', 30));
const ONLY = opt('only', '') ? String(opt('only')).split(',') : null;
const EXPLORE = Number(opt('explore', 0));
const CHROME = process.env.CHROME || 'google-chrome';
mkdirSync(OUT, { recursive: true });
const LOG = join(OUT, 'selfplay.log');
// W-320..W-322: the chat, room-code chip and cheat screenshots
const CHAT_OUT = resolve(opt('chat-out', join(OUT, 'chat')));
const CHAT = { peer: 0, self: 1, system: 2, error: 3, cheat: 4 };
writeFileSync(LOG, '');
const t0 = Date.now();
const stamp = () => ((Date.now() - t0) / 1000).toFixed(1).padStart(6);
function log(...parts) {
  const line = `[${stamp()}] ${parts.join(' ')}`;
  console.log(line);
  appendFileSync(LOG, line + '\n');
}
const results = [];
function check(name, ok, detail = '') {
  results.push({ name, ok: !!ok, detail });
  log(ok ? 'PASS' : 'FAIL', '|', name, detail ? '| ' + detail : '');
  return !!ok;
}
const sleep = ms => new Promise(r => setTimeout(r, ms));

// Menu ids (WhichMenu in include/view/menu.h).
const MENU = { main: 0, online: 3, lobby: 4, match: 7, login: 11, charSelect: 10 };
const PHASE = { idle: 0, playing: 1, roundOver: 2, seriesOver: 3 };

// ---------- static server ----------
const MIME = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm',
  '.data': 'application/octet-stream', '.json': 'application/json' };
function serve(dir) {
  const server = createServer((req, res) => {
    let p = decodeURIComponent(req.url.split('?')[0]);
    if (p === '/') p = '/tetorisu.html';
    const f = join(dir, p);
    if (!f.startsWith(dir)) { res.writeHead(403); res.end(); return; }
    try {
      const body = readFileSync(f);
      res.writeHead(200, { 'Content-Type': MIME[extname(f)] || 'application/octet-stream', 'Cache-Control': 'no-store' });
      res.end(body);
    } catch { res.writeHead(404); res.end('not found'); }
  });
  return new Promise(r => server.listen(0, '127.0.0.1', () => r(server)));
}

// ---------- CDP ----------
class Cdp {
  constructor(url) {
    this.ws = new WebSocket(url);
    this.id = 0;
    this.pending = new Map();
    this.handlers = [];
    this.ws.onmessage = ev => {
      const msg = JSON.parse(typeof ev.data === 'string' ? ev.data : Buffer.from(ev.data).toString());
      if (msg.id && this.pending.has(msg.id)) {
        const { resolve, reject } = this.pending.get(msg.id);
        this.pending.delete(msg.id);
        if (msg.error) reject(new Error(msg.error.message)); else resolve(msg.result);
      } else if (msg.method) {
        for (const h of this.handlers) h(msg.method, msg.params);
      }
    };
    this.ready = new Promise((r, j) => { this.ws.onopen = r; this.ws.onerror = j; });
  }
  send(method, params = {}) {
    const id = ++this.id;
    this.ws.send(JSON.stringify({ id, method, params }));
    return new Promise((resolve, reject) => this.pending.set(id, { resolve, reject }));
  }
  on(h) { this.handlers.push(h); }
  close() { try { this.ws.close(); } catch {} }
}

const children = [];
const tempDirs = [];
function cleanup() {
  for (const c of children) { try { process.kill(-c.pid, 'SIGKILL'); } catch {} try { c.kill('SIGKILL'); } catch {} }
  for (const d of tempDirs) { try { rmSync(d, { recursive: true, force: true }); } catch {} }
}
process.on('exit', cleanup);
process.on('SIGINT', () => { cleanup(); process.exit(130); });

async function launchChrome(name) {
  const dataDir = mkdtempSync(join(tmpdir(), `tetorisu-${name}-`));
  tempDirs.push(dataDir);
  const env = { ...process.env };
  delete env.LD_LIBRARY_PATH;
  const proc = spawn(CHROME, [
    '--headless=new', '--mute-audio', '--use-gl=angle', '--use-angle=swiftshader',
    `--user-data-dir=${dataDir}`, '--remote-debugging-port=0', '--no-first-run',
    '--no-default-browser-check', '--disable-background-timer-throttling',
    '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows',
    '--disable-extensions', '--window-size=1600,900', 'about:blank',
  ], { env, detached: true, stdio: ['ignore', 'ignore', 'pipe'] });
  children.push(proc);
  const wsUrl = await new Promise((res, rej) => {
    let buf = '';
    const to = setTimeout(() => rej(new Error('chrome did not start')), 20000);
    proc.stderr.on('data', d => {
      buf += d.toString();
      const m = buf.match(/DevTools listening on (ws:\/\/\S+)/);
      if (m) { clearTimeout(to); res(m[1]); }
    });
    proc.on('exit', c => rej(new Error('chrome exited ' + c)));
  });
  const port = new URL(wsUrl).port;
  const list = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  const page = list.find(t => t.type === 'page');
  const cdp = new Cdp(page.webSocketDebuggerUrl);
  await cdp.ready;
  return { proc, cdp };
}

// ---------- one game instance ----------
class Game {
  constructor(name, cdp) {
    this.name = name;
    this.cdp = cdp;
    this.console = [];
    this.errors = [];
    this.logFile = join(OUT, `console-${name}.log`);
    writeFileSync(this.logFile, '');
    cdp.on((method, p) => {
      if (method === 'Runtime.consoleAPICalled') {
        const text = p.args.map(a => a.value !== undefined ? String(a.value) : a.description || '').join(' ');
        this.console.push(text);
        appendFileSync(this.logFile, `[${stamp()}] ${text}\n`);
      } else if (method === 'Runtime.exceptionThrown') {
        const d = p.exceptionDetails;
        const text = (d.exception && d.exception.description) || d.text;
        this.errors.push(text);
        appendFileSync(this.logFile, `[${stamp()}] EXCEPTION ${text}\n`);
        log(`${this.name}: page exception: ${String(text).slice(0, 200)}`);
      } else if (method === 'Network.loadingFailed') {
        appendFileSync(this.logFile, `[${stamp()}] NETFAIL ${p.errorText} ${p.blockedReason || ''} ${p.corsErrorStatus ? JSON.stringify(p.corsErrorStatus) : ''}\n`);
      }
    });
  }
  async open(url) {
    await this.cdp.send('Runtime.enable');
    await this.cdp.send('Page.enable');
    await this.cdp.send('Network.enable');
    await this.cdp.send('Emulation.setDeviceMetricsOverride', { width: 1600, height: 900, deviceScaleFactor: 1, mobile: false });
    await this.cdp.send('Page.navigate', { url });
    await this.waitFor(s => s.menu === MENU.main, 60000, 'game loaded');
  }
  async eval(expr) {
    const r = await this.cdp.send('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true });
    if (r.exceptionDetails) throw new Error(r.exceptionDetails.text + ' ' + ((r.exceptionDetails.exception || {}).description || ''));
    return r.result.value;
  }
  async state() {
    try {
      const s = await this.eval(`(() => { try { return Module.ccall('tetorisuTestState','string',[],[]); } catch (e) { return null; } })()`);
      return s ? JSON.parse(s) : null;
    } catch (e) { return null; }
  }
  async waitFor(pred, timeoutMs, label) {
    const end = Date.now() + timeoutMs;
    let s = null;
    while (Date.now() < end) {
      s = await this.state();
      if (s && pred(s)) return s;
      await sleep(150);
    }
    throw new Error(`${this.name}: timed out waiting for ${label} (last state: ${JSON.stringify(s && { ...s, targets: undefined })})`);
  }
  async canvasToPage(x, y) {
    return this.eval(`(() => { const r = document.getElementById('canvas').getBoundingClientRect();
      return [r.x + ${x} * r.width / 1600, r.y + ${y} * r.height / 900]; })()`);
  }
  // Waits until the game has run `n` more frames: under SwiftShader a frame
  // can take longer than a quick press, and raylib only sees a press that
  // spans a frame boundary.
  async frames(n) {
    const s0 = await this.state();
    const f0 = s0 ? s0.frame : 0;
    const end = Date.now() + 5000;
    while (Date.now() < end) {
      const s = await this.state();
      if (s && s.frame >= f0 + n) return;
      await sleep(15);
    }
  }
  async clickAt(x, y) {
    const [px, py] = await this.canvasToPage(x, y);
    await this.cdp.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: px, y: py });
    await this.frames(2);
    await this.cdp.send('Input.dispatchMouseEvent', { type: 'mousePressed', x: px, y: py, button: 'left', clickCount: 1 });
    await this.frames(2);
    await this.cdp.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: px, y: py, button: 'left', clickCount: 1 });
    await this.frames(2);
  }
  async click(target) {
    const s = await this.waitFor(st => st.targets && st.targets[target], 10000, `target ${target}`);
    const [x, y, w, h] = s.targets[target];
    log(`${this.name}: click ${target}`);
    await this.clickAt(x + w / 2, y + h / 2);
  }
  async key(key, code, keyCode) {
    log(`${this.name}: key ${key}`);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key, code, windowsVirtualKeyCode: keyCode, nativeVirtualKeyCode: keyCode });
    await this.frames(2);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyUp', key, code, windowsVirtualKeyCode: keyCode, nativeVirtualKeyCode: keyCode });
    await this.frames(2);
  }
  // W-260: hold the restart/forfeit key (R) down; release it with keyRelease.
  async keyHoldDown(key = 'r', code = 'KeyR', keyCode = 82) {
    log(`${this.name}: hold ${key}`);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key, code, windowsVirtualKeyCode: keyCode, nativeVirtualKeyCode: keyCode });
  }
  async keyRelease(key = 'r', code = 'KeyR', keyCode = 82) {
    log(`${this.name}: release ${key}`);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyUp', key, code, windowsVirtualKeyCode: keyCode, nativeVirtualKeyCode: keyCode });
    await this.frames(2);
  }
  async type(text) {
    log(`${this.name}: type ${text}`);
    const special = { '@': ['Digit2', 50], '.': ['Period', 190], '-': ['Minus', 189], ' ': ['Space', 32],
      '/': ['Slash', 191], '!': ['Digit1', 49] };
    for (const ch of text) {
      const up = ch.toUpperCase();
      let kc = up.charCodeAt(0);
      let code = /[A-Z]/.test(up) ? 'Key' + up : 'Digit' + up;
      if (special[ch]) [code, kc] = special[ch];
      await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyDown', key: ch, code, text: ch, unmodifiedText: ch, windowsVirtualKeyCode: kc });
      await this.frames(1);
      await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyUp', key: ch, code, windowsVirtualKeyCode: kc });
      await this.frames(1);
    }
  }
  // Ctrl+<letter> (Ctrl+C copies the lobby invite)
  async ctrlKey(letter) {
    const up = letter.toUpperCase(), kc = up.charCodeAt(0);
    log(`${this.name}: ctrl+${letter}`);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17, modifiers: 2 });
    await this.frames(2);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: letter, code: 'Key' + up, windowsVirtualKeyCode: kc, modifiers: 2 });
    await this.frames(2);
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyUp', key: letter, code: 'Key' + up, windowsVirtualKeyCode: kc, modifiers: 2 });
    await this.cdp.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17 });
    await this.frames(2);
  }
  // a chat line: T opens the match column (the lobby line takes typing as is)
  async say(text, { open = false } = {}) {
    if (open) {
      await this.key('t', 'KeyT', 84);
      await this.waitFor(s => s.chat.open, 5000, 'chat open');
    }
    await this.type(text);
    await this.waitFor(s => s.chat.input === text, 5000, `chat input "${text}"`);
    await this.key('Enter', 'Enter', 13);
    await this.frames(2);
  }
  async chatShot(label) {
    mkdirSync(CHAT_OUT, { recursive: true });
    const r = await this.cdp.send('Page.captureScreenshot', { format: 'png' });
    const f = join(CHAT_OUT, `${label}.png`);
    writeFileSync(f, Buffer.from(r.data, 'base64'));
    log(`${this.name}: screenshot ${f}`);
  }
  async shot(label) {
    const r = await this.cdp.send('Page.captureScreenshot', { format: 'png' });
    const f = join(OUT, `${label}-${this.name}.png`);
    writeFileSync(f, Buffer.from(r.data, 'base64'));
    log(`${this.name}: screenshot ${f}`);
  }
}

const brief = s => s ? `fps=${s.fps} menu=${s.menu} phase=${s.phase} round=${s.round} Bo${s.seriesFormat} ${s.winsSelf}-${s.winsPeer} dead=${s.dead} peer=${s.peerConnected} cells=${s.leftCells}/${s.rightCells} pieces=${s.pieces} sent=${s.linesSent} toast="${s.toast || ''}"` : 'null';

// ---------- accounts (opt-in: --only accounts) ----------
// Talks to the project's Supabase auth with inputs that can never create an
// account or send mail: a too-short password (stopped before any request), a
// malformed address and a wrong password for an address on the reserved
// .invalid domain. Checks the request reached Supabase, its 4xx status, and
// that the message on screen is readable (no bare HTTP codes).
async function scenarioAccounts(A) {
  const auth = [];
  const byId = new Map();
  A.cdp.on((method, p) => {
    if (method === 'Network.requestWillBeSent' && p.request.url.includes('/auth/v1/')) {
      const r = { method: p.request.method, url: p.request.url.replace(/\?.*$/, ''), status: null };
      byId.set(p.requestId, r);
      auth.push(r);
    } else if (method === 'Network.responseReceived' && byId.has(p.requestId)) {
      byId.get(p.requestId).status = p.response.status;
    }
  });
  await A.click('online');
  await A.waitFor(s => s.menu === MENU.login, 10000, 'login menu');
  const fill = async (email, password) => {
    const s = await A.state();
    const [ex, ey, ew, eh] = s.targets.email, [px, py, pw, ph] = s.targets.password;
    await A.clickAt(ex + ew / 2, ey + eh / 2);
    for (let i = 0; i < 40; i++) await A.key('Backspace', 'Backspace', 8);
    await A.type(email);
    await A.clickAt(px + pw / 2, py + ph / 2);
    for (let i = 0; i < 20; i++) await A.key('Backspace', 'Backspace', 8);
    await A.type(password);
  };
  const settle = async n => { const end = Date.now() + 8000; while (Date.now() < end && auth.some(r => r.status === null)) await sleep(100); await A.frames(n); };
  const posts = () => auth.filter(r => r.method === 'POST');
  await fill('nobody@example.invalid', 'abc');
  await A.click('signup');
  await settle(4);
  let s = await A.state();
  check('accounts: short password stopped before any request', posts().length === 0, `requests ${JSON.stringify(auth)}`);
  check('accounts: short password message', s.status === 'password needs at least 6 characters', `status "${s.status}"`);
  await A.shot('accounts-short-password');
  await fill('nobody@-invalid', 'longpassword1');
  await A.click('signup');
  await settle(4);
  s = await A.state();
  const signup = posts().find(r => r.url.endsWith('/auth/v1/signup'));
  check('accounts: malformed address reaches Supabase, 4xx', signup && signup.status >= 400 && signup.status < 500, JSON.stringify(signup));
  check('accounts: no bare HTTP code shown', s.status && !/HTTP/.test(s.status), `status "${s.status}"`);
  check('accounts: still logged out', !s.loggedIn && s.menu === MENU.login, brief(s));
  await A.shot('accounts-bad-email');
  await fill('nobody@example.invalid', 'wrongpass1');
  await A.click('login');
  await settle(4);
  s = await A.state();
  const login = posts().find(r => r.url.endsWith('/auth/v1/token'));
  check('accounts: wrong login reaches Supabase, 400', login && login.status === 400, JSON.stringify(login));
  check('accounts: one POST per click, none succeeded', posts().length === 2 && posts().every(r => r.status >= 400), JSON.stringify(posts()));
  check('accounts: wrong login message', /invalid login credentials/i.test(s.status || ''), `status "${s.status}"`);
  await A.shot('accounts-wrong-login');
  log(`auth requests: ${JSON.stringify(auth)}`);
}

// ---------- flows ----------
async function toOnlineAsGuest(g) {
  await g.click('online');
  await g.waitFor(s => s.menu === MENU.login || s.menu === MENU.online, 10000, 'login or online');
  const s = await g.state();
  if (s.menu === MENU.login) {
    await g.click('guest');
    await g.waitFor(s => s.menu === MENU.online, 10000, 'online menu');
  }
}
async function hostLobby(A) {
  await A.click('host');
  const s = await A.waitFor(s => s.menu === MENU.lobby && /^[A-Z0-9]{4}$/.test(s.code), 10000, 'lobby code');
  await A.key('Escape', 'Escape', 27);
  return s.code;
}
async function joinLobby(B, code) {
  await B.click('join');
  await sleep(300);
  await B.type(code.toLowerCase());
  await B.key('Enter', 'Enter', 13);
  await B.waitFor(s => s.menu === MENU.lobby, 10000, 'joiner in lobby');
}
async function waitConnected(A, B) {
  await A.waitFor(s => s.peerConnected && s.clientName, 90000, 'host sees joiner');
  await B.waitFor(s => s.peerConnected && s.hostName, 90000, 'joiner sees host');
}
async function pickAndReady(A, B, format, charA = 'charJiawei', charB = 'charLisa') {
  await A.click('start');
  await A.waitFor(s => s.menu === MENU.charSelect, 10000, 'host char select');
  await B.waitFor(s => s.menu === MENU.charSelect, 10000, 'joiner char select');
  const charId = { charJiawei: 1, charLisa: 2, charBlank: 3 };
  await A.click(charA);
  await B.click(charB);
  await A.waitFor(s => s.selfChar === charId[charA] && s.peerChar === charId[charB], 10000, 'host sees both picks');
  await B.waitFor(s => s.selfChar === charId[charB] && s.peerChar === charId[charA], 10000, 'joiner sees both picks');
  if (format) await A.click('bo' + format);
}

async function playUntilRoundEnds(A, B, forceSide, label) {
  // the bots play; after ROUND_LIMIT seconds the harness tops out `forceSide`
  const start = Date.now();
  let forced = false;
  let sa, sb;
  let lastLog = 0;
  for (;;) {
    sa = await A.state();
    sb = await B.state();
    if (!sa || !sb) throw new Error('state unavailable');
    if (Date.now() - lastLog > 5000) {
      lastLog = Date.now();
      log(`  A ${brief(sa)}`);
      log(`  B ${brief(sb)}`);
    }
    if (sa.phase >= PHASE.roundOver && sb.phase >= PHASE.roundOver) break;
    if (!forced && Date.now() - start > ROUND_LIMIT * 1000 && sa.phase === PHASE.playing && sb.phase === PHASE.playing) {
      forced = true;
      log(`${label}: no KO after ${ROUND_LIMIT}s, topping out ${forceSide.name}`);
      await forceSide.eval(`Module.ccall('tetorisuTestTopOut', null, [], [])`);
    }
    if (Date.now() - start > (ROUND_LIMIT + 30) * 1000) throw new Error(`${label}: round never ended (A ${brief(sa)} / B ${brief(sb)})`);
    await sleep(250);
  }
  return { sa, sb, forced };
}

async function checkRoundEnd(A, B, label, expectA, expectB) {
  await sleep(700);  // the final snapshots land
  const sa = await A.state(), sb = await B.state();
  log(`${label} end: A ${brief(sa)}`);
  log(`${label} end: B ${brief(sb)}`);
  check(`${label}: both sides agree on the score`, sa.winsSelf === sb.winsPeer && sa.winsPeer === sb.winsSelf,
    `A ${sa.winsSelf}-${sa.winsPeer}, B ${sb.winsSelf}-${sb.winsPeer}`);
  if (expectA !== undefined)
    check(`${label}: score is ${expectA}-${expectB} from the host`, sa.winsSelf === expectA && sa.winsPeer === expectB,
      `A ${sa.winsSelf}-${sa.winsPeer}`);
  check(`${label}: both on the same round`, sa.round === sb.round, `A ${sa.round} B ${sb.round}`);
  check(`${label}: host's view of the joiner's board matches it`, sa.rightHash === sb.leftHash,
    `A.right ${sa.rightCells} cells / B.left ${sb.leftCells} cells`);
  check(`${label}: joiner's view of the host's board matches it`, sb.rightHash === sa.leftHash,
    `B.right ${sb.rightCells} cells / A.left ${sa.leftCells} cells`);
  check(`${label}: score card shown on both`, sa.scoreCard && sb.scoreCard);
  return { sa, sb };
}

async function scenarioSeries(A, B, format, tag, charA, charB) {
  await pickAndReady(A, B, format, charA, charB);
  await sleep(500);
  const fa = await A.state(), fb = await B.state();
  check(`${tag}: both see Bo${format}`, fa.seriesFormat === format && fb.seriesFormat === format,
    `A Bo${fa.seriesFormat} B Bo${fb.seriesFormat}`);
  await A.shot(`${tag}-charselect`);
  await B.shot(`${tag}-charselect`);
  await A.click('ready');
  await B.click('ready');
  await A.waitFor(s => s.menu === MENU.match, 15000, 'host in match');
  await B.waitFor(s => s.menu === MENU.match, 15000, 'joiner in match');
  const need = Math.floor(format / 2) + 1;
  let round = 0;
  // force alternately so a Bo3 that stalls still goes 1-1 then 2-1
  const forceOrder = [B, A, B, A, B];
  for (;;) {
    round++;
    const label = `${tag} round ${round}`;
    const sa0 = await A.waitFor(s => s.phase === PHASE.playing && s.countdown <= 0, 20000, `${label} live`);
    check(`${label}: round number is ${round}`, sa0.round === round, `got ${sa0.round}`);
    check(`${label}: fresh board at start`, sa0.dead === false);
    await sleep(4000);
    await A.shot(`${tag}-r${round}-play`);
    await B.shot(`${tag}-r${round}-play`);
    const { sa, sb, forced } = await playUntilRoundEnds(A, B, forceOrder[(round - 1) % forceOrder.length], label);
    log(`${label}: ended ${forced ? '(forced top-out)' : '(natural KO)'}`);
    const r = await checkRoundEnd(A, B, label);
    await A.shot(`${tag}-r${round}-score`);
    await B.shot(`${tag}-r${round}-score`);
    if (r.sa.winsSelf >= need || r.sa.winsPeer >= need) {
      check(`${tag}: series over phase on both`, r.sa.phase === PHASE.seriesOver && r.sb.phase === PHASE.seriesOver,
        `A ${r.sa.phase} B ${r.sb.phase}`);
      break;
    }
    check(`${label}: next round starts without clicks`, true);
    if (round > format) { check(`${tag}: series ended within ${format} rounds`, false); break; }
  }
  const back = await A.waitFor(s => s.menu === MENU.lobby, 15000, 'host back in lobby after the series');
  const backB = await B.waitFor(s => s.menu === MENU.lobby, 15000, 'joiner back in lobby after the series');
  check(`${tag}: both return to the lobby after the series`, back && backB);
  check(`${tag}: still connected in the lobby`, back.peerConnected && backB.peerConnected);
  await A.shot(`${tag}-lobby-after`);
  await B.shot(`${tag}-lobby-after`);
}

async function scenarioLeave(A, B, leaver, tag) {
  await pickAndReady(A, B, 3);
  await A.click('ready');
  await B.click('ready');
  await A.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'match live');
  await B.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'match live');
  await sleep(3000);
  const stayer = leaver === A ? B : A;
  log(`${tag}: ${leaver.name} presses Back mid-match`);
  await leaver.click('back');
  const hostEnd = await A.waitFor(s => s.menu === MENU.lobby, 20000, 'host back at its lobby');
  const joinEnd = await B.waitFor(s => s.menu === MENU.online, 20000, 'joiner back at the online menu');
  check(`${tag}: host returns to its hosting lobby`, hostEnd.menu === MENU.lobby && hostEnd.hosting);
  check(`${tag}: host keeps the same lobby code`, hostEnd.code === A.code, `${hostEnd.code} vs ${A.code}`);
  check(`${tag}: joiner returns to the online menu`, joinEnd.menu === MENU.online);
  const st = await stayer.state();
  check(`${tag}: "opponent left" toast on the side that stayed`, /opponent left/i.test(st.toast || ''), `toast="${st.toast}"`);
  check(`${tag}: series cancelled on both`, hostEnd.phase === PHASE.idle && joinEnd.phase === PHASE.idle,
    `A ${hostEnd.phase} B ${joinEnd.phase}`);
  await A.shot(`${tag}-host`);
  await B.shot(`${tag}-joiner`);
  const a2 = await A.waitFor(s => !s.peerConnected, 20000, 'host lobby waiting for a new player');
  check(`${tag}: host lobby waits for a new player`, !a2.peerConnected);
}

// W-260: holding R for 2 s forfeits the round; the peer is credited the win
// and the series carries on as after a top-out. Bo3: B forfeits (0-1 from B),
// A forfeits (1-1), B forfeits again (host takes it 2-1), then the lobby.
async function holdForfeit(g, other, tag) {
  await g.keyHoldDown();
  const end = Date.now() + 12000;
  let s;
  while (Date.now() < end) {
    s = await g.state();
    if (s && s.phase >= PHASE.roundOver) break;
    await sleep(100);
  }
  await g.keyRelease();
  check(`${tag}: ${g.name} holding R ends the round`, s && s.phase >= PHASE.roundOver, brief(s));
  await other.waitFor(o => o.phase >= PHASE.roundOver, 10000, `${tag}: ${other.name} sees the round end`);
}
async function scenarioForfeit(A, B) {
  await pickAndReady(A, B, 3);
  await A.click('ready');
  await B.click('ready');
  const live = async () => {
    await A.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'forfeit: round live');
    await B.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'forfeit: round live');
  };
  await live();
  await sleep(1500);
  // a short hold shows the bar and a release drops it, the round goes on
  await B.keyHoldDown();
  await sleep(900);
  let sb = await B.state();
  check('forfeit: the bar fills while R is held', sb.hold > 0.15 && sb.hold < 0.95, `hold=${sb.hold}`);
  await B.shot('forfeit-hold');
  await B.keyRelease();
  sb = await B.state();
  check('forfeit: releasing early resets the bar', sb.hold === 0, `hold=${sb.hold}`);
  check('forfeit: the round goes on after a short hold', sb.phase === PHASE.playing && !sb.dead, brief(sb));
  await sleep(500);
  await holdForfeit(B, A, 'forfeit r1');
  let { sa, sb: sb1 } = await checkRoundEnd(A, B, 'forfeit r1', 1, 0);
  check('forfeit r1: both see a forfeit', sa.roundReason === 1 && sb1.roundReason === 1, `A ${sa.roundReason} B ${sb1.roundReason}`);
  check('forfeit r1: joiner lost the round', sb1.lastWinnerSelf === false && sa.lastWinnerSelf === true);
  await A.shot('forfeit-r1-score');
  await B.shot('forfeit-r1-score');
  await live();
  const r2 = await A.state();
  check('forfeit r2: next round starts by itself', r2.round === 2, `round ${r2.round}`);
  await sleep(1000);
  await holdForfeit(A, B, 'forfeit r2');
  ({ sa } = await checkRoundEnd(A, B, 'forfeit r2', 1, 1));
  check('forfeit r2: reason is forfeit', sa.roundReason === 1);
  await live();
  await sleep(1000);
  await holdForfeit(B, A, 'forfeit r3');
  ({ sa } = await checkRoundEnd(A, B, 'forfeit r3', 2, 1));
  check('forfeit: series over on both', sa.phase === PHASE.seriesOver);
  await A.shot('forfeit-final');
  const back = await A.waitFor(s => s.menu === MENU.lobby, 15000, 'host back in lobby after the forfeit series');
  const backB = await B.waitFor(s => s.menu === MENU.lobby, 15000, 'joiner back in lobby after the forfeit series');
  check('forfeit: both return to the lobby, connected', back.peerConnected && backB.peerConnected);
}

// W-301: A plays Jiawei and goes into Zen (through the test hook, so it does
// not wait for charge); B must see it through the state packet's Zen bytes,
// with the same zen-line count, and see it end when A releases. Boards stay
// in sync throughout.
async function boardsAgree(A, B, ms) {
  const end = Date.now() + ms;
  let sa, sb;
  while (Date.now() < end) {
    sa = await A.state(); sb = await B.state();
    if (sa.leftHash === sb.rightHash && sb.leftHash === sa.rightHash) return true;
    await sleep(60);
  }
  return false;
}
// W-332: B2B and Surge from the other side. A's streak (set through the test
// hook) reaches B in the state packet's surge bytes and hangs on B's opponent
// lantern; a release reaches B as a new surge serial, its segments land as
// garbage and the boards stay in sync. A's own bot keeps playing, so its
// streak may move on by itself: the checks accept what A reports.
async function scenarioSurgeChecks(A, B) {
  const surge = what => A.eval(`Module.ccall('tetorisuTestSurge', null, ['number'], [${what}])`);
  await surge(9);
  const sb = await B.waitFor(s => s.surge.remoteKnown && s.surge.remoteB2b >= 9, 5000, 'surge: joiner sees the streak');
  check('surge: the joiner sees the host\'s B2B x9 or more', sb.surge.remoteB2b >= 9, JSON.stringify(sb.surge));
  check('surge: the joiner\'s opponent lantern shows it', sb.surge.shown[1] >= 9, JSON.stringify(sb.surge));
  const before = (await B.state()).surge.remoteSerial;
  await surge(9);
  await surge(-1);
  const rb = await B.waitFor(s => s.surge.remoteSerial !== before, 5000, 'surge: joiner sees the release');
  check('surge: the joiner sees the release (new serial)', rb.surge.remoteSerial !== before,
    `serial ${before} -> ${rb.surge.remoteSerial}`);
  await sleep(150);
  await B.shot('surge-release-joiner');
  await A.shot('surge-release-host');
  check('surge: boards agree after the release', await boardsAgree(A, B, 6000));
}
// W-350: Jiawei's multi-step Undo from the other side. A (Jiawei) is held
// still once its history is 3+ steps deep; three undos in a row restore three
// earlier boards on A, and B's view of A follows. The autoplayer never undoes
// by itself, and an undo never takes back sent lines (linesSent only grows).
async function scenarioUndoChecks(A, B) {
  const fx = what => A.eval(`Module.ccall('tetorisuTestFx', null, ['number'], [${what}])`);
  let sa = await A.state();
  check('undo: the host has all 10 charges (its autoplayer never undoes)', sa.undo.charges === 10, JSON.stringify(sa.undo));
  let held = null;
  for (let t = 0; t < 30 && !held; t++) {
    await fx(20);
    await sleep(150);
    sa = await A.state();
    if (sa.undo.depth >= 3) { held = sa; break; }
    await fx(21);
    await sleep(500);
  }
  check('undo: the host built a history 3+ steps deep', held !== null, JSON.stringify(sa.undo));
  if (!held) { await fx(21); return; }
  await boardsAgree(A, B, 4000);
  const done = await A.eval(`Module.ccall('tetorisuTestUndo', 'number', ['number'], [3])`);
  const after = await A.state();
  check('undo: three undos in a row, one charge and one step each',
    done === 3 && after.undo.charges === held.undo.charges - 3 && after.undo.depth === held.undo.depth - 3 &&
    after.pieces === held.pieces - 3, `done ${done}, ${JSON.stringify(held.undo)} -> ${JSON.stringify(after.undo)}, pieces ${held.pieces} -> ${after.pieces}`);
  check('undo: the host\'s board went back', after.leftHash !== held.leftHash,
    `cells ${held.leftCells} -> ${after.leftCells}`);
  check('undo: sent lines are never taken back', after.linesSent === held.linesSent, `${held.linesSent} -> ${after.linesSent}`);
  let sb = null;
  try { sb = await B.waitFor(s => s.rightHash === after.leftHash, 5000, 'undo: joiner sees the undone board'); } catch (e) { log(String(e)); }
  check('undo: the joiner sees the host\'s board after a multi-step undo', sb !== null && sb.rightCells === after.leftCells,
    sb ? `joiner sees ${sb.rightCells} cells` : 'no match');
  check('undo: boards agree after the undo', await boardsAgree(A, B, 4000));
  await fx(21);
}
async function scenarioZen(A, B) {
  await pickAndReady(A, B, 1, 'charJiawei', 'charLisa');
  await A.click('ready');
  await B.click('ready');
  await A.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'zen: round live');
  await B.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'zen: round live');
  await sleep(2500);
  await scenarioUndoChecks(A, B);
  const zen = what => A.eval(`Module.ccall('tetorisuTestZen', null, ['number'], [${what}])`);
  const before = await B.state();
  check('zen: the joiner knows the host is not in Zen', before.zen.remoteKnown && !before.zen.remoteActive, JSON.stringify(before.zen));
  // the host's release count so far: its autoplayer (Jiawei) may have used Zen
  // in the earlier matches, and the count is never reset
  const hostBefore = await A.state();
  await zen(1);
  const sa = await A.waitFor(s => s.zen.active, 5000, 'zen: host in Zen');
  const sb = await B.waitFor(s => s.zen.remoteActive, 5000, 'zen: joiner sees the host in Zen');
  check('zen: the joiner sees the host enter Zen', sa.zen.active && sb.zen.remoteActive);
  await zen(3);
  await zen(3);
  const la = await A.waitFor(s => s.zen.lines >= 2, 5000, 'zen: host banked 2 lines');
  const lb = await B.waitFor(s => s.zen.remoteLines === la.zen.lines, 5000, 'zen: joiner sees the zen lines');
  check('zen: the joiner sees the same zen-line count', lb.zen.remoteLines === la.zen.lines,
    `host ${la.zen.lines}, joiner sees ${lb.zen.remoteLines}`);
  check('zen: boards agree during Zen', await boardsAgree(A, B, 4000));
  await sleep(900);
  // W-480: the side band holds his Zen pose on both clients while Zen lasts:
  // the host's own (side 0) and the joiner's from the Zen bytes (side 1)
  const ha = await A.state(), hb = await B.state();
  if (ha.zen.active && hb.zen.remoteActive) {
    check('zen: the host\'s side band holds his Zen pose', ha.duel.zenBand[0] && !ha.duel.zenBand[1], JSON.stringify(ha.duel));
    check('zen: the joiner\'s side band holds the host\'s Zen pose', hb.duel.zenBand[1] && !hb.duel.zenBand[0],
      JSON.stringify(hb.duel));
  } else {
    log('zen: the host\'s bot released Zen before the side-band check');
  }
  await A.shot('zen-host');
  await B.shot('zen-joiner');
  // A's own bot (Jiawei's Zen policy) may release first, e.g. when garbage
  // puts it in danger; either way exactly one release must follow the bank.
  const pre = await A.state();
  let ra;
  if (pre.zen.active) {
    await zen(2);
    ra = await A.waitFor(s => !s.zen.active && s.zen.releases > pre.zen.releases, 5000, 'zen: host released');
    check('zen: the release clears every zen line', ra.zen.released === pre.zen.lines, `released ${ra.zen.released} of ${pre.zen.lines}`);
  } else {
    log('zen: the host\'s bot released Zen itself before the harness did');
    ra = pre;
    check('zen: the release clears every zen line',
      ra.zen.releases === hostBefore.zen.releases + 1 && ra.zen.released >= la.zen.lines,
      `releases ${hostBefore.zen.releases} -> ${ra.zen.releases}, released ${ra.zen.released}, banked ${la.zen.lines}+`);
  }
  check('zen: the release is one attack of round(lines x 0.8)',
    ra.zen.releaseSent === Math.round(ra.zen.released * 0.8) && ra.zen.releaseSent > 0,
    `${ra.zen.released} lines -> ${ra.zen.releaseSent}`);
  const rb = await B.waitFor(s => !s.zen.remoteActive, 5000, 'zen: joiner sees the release');
  check('zen: the joiner sees the host leave Zen', !rb.zen.remoteActive);
  // W-400: Jiawei's Zen cut-in played once on each client: the host's own
  // band, and the joiner's from the Zen bytes (the opponent's side). Read
  // after the release so the polling never shifts the Zen timing above.
  const ua = await A.state(), ub = await B.state();
  check('zen: the host played his Zen cut-in once', ua.duel.ult[0] === 1 && ua.duel.ult[1] === 0, JSON.stringify(ua.duel));
  check('zen: the joiner played the host\'s Zen cut-in once', ub.duel.ult[1] === 1 && ub.duel.ult[0] === 0,
    JSON.stringify(ub.duel));
  await sleep(250);
  // W-480: and it has closed once Zen is over, on both
  const closed = async (P, side) => { try { return await P.waitFor(s => !s.duel.zenBand[side], 3000, 'side band closed'); } catch { return P.state(); } };
  const ea = await closed(A, 0), eb = await closed(B, 1);
  check('zen: the side band closed when Zen ended', !ea.duel.zenBand[0] && !eb.duel.zenBand[1],
    JSON.stringify({ host: ea.duel.zenBand, joiner: eb.duel.zenBand }));
  await A.shot('zen-release-host');
  await B.shot('zen-release-joiner');
  check('zen: boards agree after the release', await boardsAgree(A, B, 4000));
  await scenarioSurgeChecks(A, B);
  await B.eval(`Module.ccall('tetorisuTestTopOut', null, [], [])`);
  await A.waitFor(s => s.phase >= PHASE.roundOver, 10000, 'zen: round over (host)');
  await B.waitFor(s => s.phase >= PHASE.roundOver, 10000, 'zen: round over (joiner)');
  await checkRoundEnd(A, B, 'zen', 1, 0);
  const back = await A.waitFor(s => s.menu === MENU.lobby, 15000, 'host back in lobby after the zen round');
  const backB = await B.waitFor(s => s.menu === MENU.lobby, 15000, 'joiner back in lobby after the zen round');
  check('zen: both return to the lobby, connected', back.peerConnected && backB.peerConnected);
}

// ---------- W-320..W-322: chat, the room-code chip, cheats ----------
// Lobby: the host closed the code popup (hostLobby presses Escape) and the code
// is still on the chip; copy by button and by Ctrl+C; the lobby chat both ways;
// a command typed online is refused and never reaches the other side.
async function scenarioChatLobby(A, B) {
  let sa = await A.state();
  check('chat: host chip shown after closing the popup', sa.chat.chip && sa.targets.codeChip && sa.code === A.code,
    JSON.stringify(sa.chat));
  check('chat: lobby panel with the room line', sa.targets.chatPanel && sa.chat.lines >= 1, JSON.stringify(sa.chat));
  await A.chatShot('lobby-chip-host');
  await A.click('copy');
  sa = await A.waitFor(s => s.chat.copied, 3000, 'copied toast');
  const wantInvite = new RegExp(`^Yomiya room ${A.code}: http.*\\?room=${A.code}$`);
  check('chat: copy button copies the invite link', wantInvite.test(sa.chat.lastCopy), `"${sa.chat.lastCopy}"`);
  const page = await A.eval('window.tetorisuLastCopy || ""');
  check('chat: the page clipboard path got the same text', page === sa.chat.lastCopy, `"${page}"`);
  await A.chatShot('lobby-copied-toast');
  await A.waitFor(s => !s.chat.copied, 4000, 'toast gone');
  await A.ctrlKey('c');
  sa = await A.waitFor(s => s.chat.copied, 3000, 'copied toast after Ctrl+C');
  check('chat: Ctrl+C copies the invite too', wantInvite.test(sa.chat.lastCopy), `"${sa.chat.lastCopy}"`);
  const sb0 = await B.state();
  check('chat: joiner sees the room code chip', sb0.chat.chip, JSON.stringify(sb0.chat));
  // host -> joiner, by just typing in the lobby
  await A.say('hi from A');
  let sb = await B.waitFor(s => s.chat.last === 'hi from A', 8000, 'joiner gets the lobby message');
  check('chat: lobby message arrives under the host name', sb.chat.lastKind === CHAT.peer && sb.chat.lastName === sb.hostName,
    JSON.stringify(sb.chat));
  sa = await A.state();
  check('chat: lobby input keeps the focus after Enter', sa.chat.open && sa.chat.input === '', JSON.stringify(sa.chat));
  await B.say('gl hf');
  sa = await A.waitFor(s => s.chat.last === 'gl hf', 8000, 'host gets the reply');
  check('chat: reply arrives under the joiner name', sa.chat.lastKind === CHAT.peer && sa.chat.lastName === sa.clientName);
  // a command online: refused locally, nothing sent
  const linesA = sa.chat.lines;
  await B.say('/give 50');
  sb = await B.state();
  check('chat: command refused in the online lobby', sb.chat.lastKind === CHAT.error &&
    sb.chat.last === 'commands are disabled in multiplayer', JSON.stringify(sb.chat));
  await sleep(1200);
  sa = await A.state();
  check('chat: the refused command never reached the host', sa.chat.lines === linesA && !/give/.test(sa.chat.last),
    JSON.stringify(sa.chat));
  await B.chatShot('lobby-chat-joiner-rejected');
  await A.chatShot('lobby-chat-host');
  for (const g of [A, B]) {
    await g.key('Escape', 'Escape', 27);
    const s = await g.state();
    check(`chat: Esc leaves the lobby line on ${g.name}, still in the lobby`, !s.chat.open && s.menu === MENU.lobby, brief(s));
  }
}
// Match: T opens the left column, game keys stay out, a round trip, a refused
// command, the fading log; the series history carries back into the lobby.
async function scenarioChatMatch(A, B) {
  await pickAndReady(A, B, 1);
  await A.click('ready');
  await B.click('ready');
  await A.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'chat: round live');
  await B.waitFor(s => s.menu === MENU.match && s.phase === PHASE.playing && s.countdown <= 0, 20000, 'chat: round live');
  await sleep(800);
  await A.key('t', 'KeyT', 84);
  let sa = await A.waitFor(s => s.chat.open, 5000, 'chat column open');
  check('chat: T opens the match column', sa.targets.chatColumn, JSON.stringify(sa.targets));
  await A.type('nice stack');
  sa = await A.state();
  check('chat: typing goes to the column', sa.chat.input === 'nice stack', `"${sa.chat.input}"`);
  check('chat: the match keeps running while typing', sa.phase === PHASE.playing && !sa.dead, brief(sa));
  await A.chatShot('match-chat-open-online');
  await A.key('Enter', 'Enter', 13);
  let sb = await B.waitFor(s => s.chat.last === 'nice stack', 8000, 'joiner gets the match message');
  check('chat: match message arrives', sb.chat.lastKind === CHAT.peer, JSON.stringify(sb.chat));
  sa = await A.state();
  check('chat: Enter sends and closes the column input', !sa.chat.open, JSON.stringify(sa.chat));
  sb = await B.state();
  check('chat: the closed column shows the new line', !!sb.targets.chatColumn, JSON.stringify(sb.targets));
  await B.chatShot('match-chat-incoming-online');
  const linesA = sa.chat.lines;
  await B.say('/send 4', { open: true });
  sb = await B.state();
  check('chat: /send refused in an online match', sb.chat.lastKind === CHAT.error &&
    sb.chat.last === 'commands are disabled in multiplayer', JSON.stringify(sb.chat));
  check('chat: no cheats online', !sb.chat.cheats);
  await B.chatShot('match-rejected-online');
  await sleep(1000);
  sa = await A.state();
  // (the incoming meter moves with the bots' own clears, so the check is the
  // host's log: no new line arrived)
  check('chat: the refused /send sent nothing', sa.chat.lines === linesA && sa.chat.last === 'nice stack',
    `lines ${linesA} -> ${sa.chat.lines}, last "${sa.chat.last}"`);
  // the column fades out after ~8 s
  await sleep(7600 - 1000);
  await A.chatShot('match-chat-fading-online');
  await sleep(3000);
  sa = await A.state();
  check('chat: the closed column is gone after the fade', !sa.targets.chatColumn, JSON.stringify(sa.targets));
  const linesMatch = sa.chat.lines;
  await holdForfeit(B, A, 'chat');
  const back = await A.waitFor(s => s.menu === MENU.lobby, 20000, 'host back in the lobby');
  await B.waitFor(s => s.menu === MENU.lobby, 20000, 'joiner back in the lobby');
  check('chat: the series history carries into the lobby', back.chat.lines >= linesMatch, `${linesMatch} -> ${back.chat.lines}`);
  check('chat: host chip back between series', back.chat.chip && back.code === A.code, JSON.stringify(back.chat));
  await A.chatShot('lobby-between-series');
}
// Offline in a third browser: /help in solo, solo /send refused, /send vs the
// bot, the CHEATS tag on the stats panel and the results card, the fading log.
async function scenarioCheats(url) {
  const cc = await launchChrome('C');
  const C = new Game('C', cc.cdp);
  try {
    await C.open(url);
    await C.click('solo');
    await C.click('justMe');
    await C.waitFor(s => s.menu === 8, 10000, 'char select');
    await C.click('play');
    await C.waitFor(s => s.menu === 6 && s.countdown <= 0, 15000, 'solo game');
    await C.say('/help', { open: true });
    let s = await C.state();
    check('cheats: /help answers in the chat', s.chat.lastKind === CHAT.cheat && /cheats/i.test(s.chat.last), JSON.stringify(s.chat));
    check('cheats: /help alone is not a cheat', !s.chat.cheats);
    await C.say('/send 2', { open: true });
    s = await C.state();
    check('cheats: solo /send points to /garbage', s.chat.lastKind === CHAT.error && /\/garbage/.test(s.chat.last), s.chat.last);
    await C.key('t', 'KeyT', 84);
    await C.type('/piece');
    await C.chatShot('solo-help');
    await C.key('Escape', 'Escape', 27);
    s = await C.state();
    check('cheats: Esc closes the column, no pause', !s.chat.open && !s.chat.paused, JSON.stringify(s.chat));
    // vs bot
    await C.open(url);
    await C.click('solo');
    await C.click('vsBot');
    await C.waitFor(s => s.menu === 2, 10000, 'bot menu');
    await C.click('start');
    await C.waitFor(s => s.menu === 8, 10000, 'char select');
    await C.click('play');
    await C.waitFor(s => s.menu === 6 && s.countdown <= 0, 15000, 'vs bot game');
    await sleep(1500);
    const before = await C.state();
    await C.say('/send 4', { open: true });
    s = await C.state();
    check('cheats: /send 4 vs the bot', s.chat.lastKind === CHAT.cheat && s.chat.cheats &&
      (s.chat.botIncoming >= 4 || s.rightCells > before.rightCells), JSON.stringify(s.chat));
    await C.say('/give 100', { open: true });
    await sleep(1500);
    await C.chatShot('vsbot-send-applied');
    await C.chatShot('cheats-tag');
    await sleep(8600 - 1500);
    await C.chatShot('chat-log-fading');
    await C.eval(`Module.ccall('tetorisuTestFx', null, ['number'], [5])`);
    await sleep(1500);
    await C.chatShot('cheats-results');
    check('no page exceptions on C', C.errors.length === 0, C.errors.slice(0, 2).join(' | '));
  } finally {
    C.cdp.close();
  }
}

async function main() {
  if (opt('build', false)) {
    log('building wasm (web/build-wasm.sh)');
    execFileSync('bash', [join(ROOT, 'web/build-wasm.sh')], { stdio: 'inherit' });
  }
  const webOut = join(ROOT, 'web/out');
  if (!existsSync(join(webOut, 'tetorisu.wasm'))) throw new Error('web/out has no build; run with --build');
  const server = await serve(webOut);
  const url = `http://127.0.0.1:${server.address().port}/tetorisu.html?autoplay=${PPS}`;
  log(`serving ${webOut} at ${url}`);
  if (ONLY && ONLY.length === 1 && ONLY[0] === 'accounts') {
    const ca = await launchChrome('A');
    const A = new Game('A', ca.cdp);
    try {
      await A.open(url);
      await scenarioAccounts(A);
      check('no page exceptions on A', A.errors.length === 0, A.errors.slice(0, 2).join(' | '));
    } catch (e) {
      check('scenario ran to completion', false, e.message);
      try { await A.shot('zz-failure'); } catch {}
    } finally {
      A.cdp.close();
      server.close();
      cleanup();
    }
    const failed = results.filter(r => !r.ok);
    log(`${results.length - failed.length}/${results.length} checks passed`);
    writeFileSync(join(OUT, 'results.json'), JSON.stringify(results, null, 2));
    process.exit(failed.length ? 1 : 0);
  }
  const ca = await launchChrome('A'), cb = await launchChrome('B');
  const A = new Game('A', ca.cdp), B = new Game('B', cb.cdp);
  try {
    await Promise.all([A.open(url), B.open(url)]);
    log('both games loaded');
    await A.shot('00-main');
    await Promise.all([toOnlineAsGuest(A), toOnlineAsGuest(B)]);
    await A.frames(30);  // the online menu fetches the leaderboard on entry
    for (const g of [A, B]) {
      const s = await g.state();
      check(`guest ${g.name}: online menu without an HTTP error`, s && !/HTTP|failed/.test(s.status || ''), `status "${s && s.status}"`);
    }
    await A.shot('01-online');
    A.code = await hostLobby(A);
    log(`lobby code ${A.code}`);
    await joinLobby(B, A.code);
    await waitConnected(A, B);
    await A.shot('02-lobby');
    await B.shot('02-lobby');
    if (EXPLORE > 0) {
      await pickAndReady(A, B, 3);
      await A.click('ready');
      await B.click('ready');
      const end = Date.now() + EXPLORE * 1000;
      let i = 0;
      while (Date.now() < end) {
        log(`A ${JSON.stringify({ ...(await A.state()), targets: undefined })}`);
        log(`B ${JSON.stringify({ ...(await B.state()), targets: undefined })}`);
        if (i++ % 5 === 0) { await A.shot(`explore-${i}`); await B.shot(`explore-${i}`); }
        await sleep(2000);
      }
      return;
    }
    const want = n => !ONLY || ONLY.includes(n);
    if (want('chat')) {
      log('=== scenario: lobby chat and the room code chip ===');
      await scenarioChatLobby(A, B);
      log('=== scenario: match chat ===');
      await scenarioChatMatch(A, B);
    }
    if (want('series')) {
      log('=== scenario: Bo3 series ===');
      await scenarioSeries(A, B, 3, 'bo3', 'charJiawei', 'charLisa');
    }
    if (want('rematch')) {
      log('=== scenario: rematch from the lobby as Bo1 ===');
      await scenarioSeries(A, B, 1, 'bo1', 'charBlank', 'charLisa');
    }
    if (want('forfeit')) {
      log('=== scenario: hold R to forfeit ===');
      await scenarioForfeit(A, B);
    }
    if (want('format')) {
      log('=== scenario: joiner sets the format ===');
      await A.click('start');
      await B.waitFor(s => s.menu === MENU.charSelect, 10000, 'joiner char select');
      await B.click('bo5');
      await sleep(800);
      let sa = await A.state(), sb = await B.state();
      check('format: joiner clicks Bo5, host sees Bo5', sa.seriesFormat === 5 && sb.seriesFormat === 5, `A ${sa.seriesFormat} B ${sb.seriesFormat}`);
      await A.click('bo3');
      await sleep(800);
      sa = await A.state(); sb = await B.state();
      check('format: host clicks Bo3 after, both Bo3', sa.seriesFormat === 3 && sb.seriesFormat === 3, `A ${sa.seriesFormat} B ${sb.seriesFormat}`);
      await B.shot('format-joiner');
      await B.click('back');
      await A.waitFor(s => s.menu === MENU.lobby, 15000, 'host lobby after joiner left char select');
      await B.waitFor(s => s.menu === MENU.online, 15000, 'joiner online after leaving char select');
      await A.waitFor(s => !s.peerConnected, 20000, 'host sees joiner gone');
      await joinLobby(B, A.code);
      await waitConnected(A, B);
    }
    if (want('zen')) {
      log('=== scenario: Zen seen from the other side ===');
      await scenarioZen(A, B);
    }
    if (want('leave-joiner')) {
      log('=== scenario: joiner leaves mid-match ===');
      await scenarioLeave(A, B, B, 'leave-joiner');
      await joinLobby(B, A.code);
      await waitConnected(A, B);
    }
    if (want('leave-host')) {
      log('=== scenario: host leaves mid-match ===');
      await scenarioLeave(A, B, A, 'leave-host');
    }
    check('no page exceptions on A', A.errors.length === 0, A.errors.slice(0, 2).join(' | '));
    check('no page exceptions on B', B.errors.length === 0, B.errors.slice(0, 2).join(' | '));
    if (want('cheats')) {
      log('=== scenario: offline cheats ===');
      await scenarioCheats(url);
    }
  } catch (e) {
    check('scenario ran to completion', false, e.message);
    try { await A.shot('zz-failure'); await B.shot('zz-failure'); } catch {}
  } finally {
    A.cdp.close(); B.cdp.close();
    server.close();
    cleanup();
  }
  const failed = results.filter(r => !r.ok);
  log(`${results.length - failed.length}/${results.length} checks passed`);
  writeFileSync(join(OUT, 'results.json'), JSON.stringify(results, null, 2));
  process.exit(failed.length ? 1 : 0);
}
main().catch(e => { log('fatal', e.stack || e.message); cleanup(); process.exit(2); });
