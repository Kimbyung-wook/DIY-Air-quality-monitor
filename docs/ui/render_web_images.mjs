// 실시간 웹 화면 확인 + 그림 저장 (docs/ui/web_*.png). Node 22 이상, 추가 패키지 없음 (Edge/Chrome을 DevTools 프로토콜로)
// 실행: 1) firmware에서  python -X utf8 tools/web_fake.py   2) 저장소 맨 위에서  node docs/ui/render_web_images.mjs
import { spawn } from 'node:child_process';
import { existsSync, mkdtempSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url)), BASE = 'http://127.0.0.1:8770', PORT = 9333;
const exe = ['C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe'].find(existsSync);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const br = spawn(exe, ['--headless=new', '--disable-gpu', `--remote-debugging-port=${PORT}`, '--no-first-run',
  `--user-data-dir=${mkdtempSync(join(tmpdir(), 'aqweb-'))}`, 'about:blank'], { stdio: 'ignore' });
const KEEP = ['phone', 'phone_mix', 'phone_graph', 'phone_lost', 'pc'];  // 저장하는 그림 (나머지 상황은 검사만)
let bad = 0;
const check = (name, ok, more = '') => { if (!ok) bad++; console.log((ok ? '  통과 ' : '  실패 ') + name + (more ? '  ' + more : '')); };
const mode = m => fetch(`${BASE}/_mode?m=${m}`);
const count = async () => (await (await fetch(`${BASE}/_count`)).json());

try {
  let tabs;
  for (let i = 0; i < 50 && !tabs; i++) { await sleep(200); tabs = await fetch(`http://127.0.0.1:${PORT}/json`).then(r => r.json()).catch(() => null); }
  const ws = new WebSocket(tabs.find(t => t.type === 'page').webSocketDebuggerUrl);
  await new Promise(r => { ws.onopen = r; });
  let id = 0; const wait = new Map(), errors = [], urls = []; let slow = 0;
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (m.id) { wait.get(m.id)(m.result ?? m.error); wait.delete(m.id); }
    if (m.method === 'Runtime.exceptionThrown') errors.push(m.params.exceptionDetails.text);
    if (m.method === 'Log.entryAdded' && /Content Security/.test(m.params.entry.text)) errors.push(m.params.entry.text);
    if (m.method === 'Network.requestWillBeSent') urls.push(m.params.request.url);
  };
  const send = (method, params = {}) => new Promise(r => { wait.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const js = async x => (await send('Runtime.evaluate', { expression: x, awaitPromise: true, returnByValue: true })).result?.value;
  for (const d of ['Page', 'Runtime', 'Log', 'Network']) await send(d + '.enable');
  const size = (w, h) => send('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 2, mobile: w < 700 });
  const open = async (path = '/') => { const t0 = Date.now(); await send('Page.navigate', { url: BASE + path }); await sleep(300);
    // 첫 값(또는 끊김 안내)까지
    while (Date.now() - t0 < 9000 && !(await js("!document.getElementById('age')||document.getElementById('link').textContent!=='연결 중'"))) await sleep(50);
    slow = Math.max(slow, Date.now() - t0); await sleep(300); };
  const text = () => js("document.getElementById('app').innerText");
  const pick = n => js(`[...document.querySelectorAll('.t')].find(b=>b.firstChild.childNodes[1].data==='${n}').click()`);
  const shot = async name => {
    const h = await js('document.documentElement.scrollHeight'), w = await js('innerWidth');
    const over = await js('document.documentElement.scrollWidth>innerWidth');
    check(`${name}: 가로로 안 넘침`, !over);
    if (!KEEP.includes(name)) return;
    if (name !== 'phone_lost') await js('dots(true)');  // 갱신 신호가 켜진 순간 (0.3초)으로 찍음
    const r = await send('Page.captureScreenshot', { captureBeyondViewport: true, clip: { x: 0, y: 0, width: w, height: h, scale: 1 } });
    writeFileSync(join(HERE, `web_${name}.png`), Buffer.from(r.data, 'base64'));
  };

  await size(390, 844);
  await mode('normal'); await open();
  let t = await text();
  check('정상: 갱신 시각·펌웨어·센서', /연결됨[\s\S]*\d+초 전/.test(t) && t.includes('0.4.1-fake') && t.includes('ZE07-CO') && t.includes('평소'));
  await shot('phone');
  const c0 = await count(); await pick('CO2'); await sleep(40000); const c1 = await count();
  const dn = k => (c1[k] ?? 0) - (c0[k] ?? 0);
  check('40초 요청 수', dn('/api/status') >= 17 && dn('/api/status') <= 21 && dn('/api/info') <= 2 && dn('/api/settings') <= 1,
    `status ${dn('/api/status')}, info ${dn('/api/info')}, settings ${dn('/api/settings')}`);
  await shot('phone_graph');
  await size(1100, 800); await sleep(1200); await shot('pc');
  await size(320, 640); await sleep(300); check('320px: 가로로 안 넘침', !(await js('document.documentElement.scrollWidth>innerWidth')));
  await size(390, 844);

  await mode('down'); await sleep(9500);
  t = await text();
  check('끊김: 안내와 마지막 값 시각', t.includes('연결 끊김') && /아래는 \d\d:\d\d:\d\d에 받은 값/.test(t));
  await shot('phone_lost');
  await mode('normal'); await js("document.getElementById('retry').click()"); await sleep(1200);
  check('다시 이어짐', !(await text()).includes('연결 끊김'));
  await mode('slow'); await sleep(13000); check('늦은 응답(10초)도 옛 값으로 표시', (await text()).includes('에 받은 값')); await mode('normal'); await sleep(22000);
  check('늦은 응답 뒤 이어짐', !(await text()).includes('에 받은 값'));
  await mode('bad'); await sleep(9500); check('JSON이 아닌 응답 = 끊김', (await text()).includes('연결 끊김')); await mode('normal');

  for (const [m, words] of [['alert', ['경고', '위험', '높음', '매우 높음']], ['warmup', ['예열 2:30', '학습', '예열 중']],
    ['fault', ['오류 · 팬 오류', '오류 · 응답 없음', '오류 · 신호 없음', '--']], ['missing', ['SEN68', '없음', '--']], ['null', ['--', '없음']],
    ['mix', ['예열 9:43', '학습', '경고', '오류 · 응답 없음', '없음']]]) {
    await mode(m); await open(); t = await text();
    check(`${m}: ${words.join(', ')}`, words.every(x => t.includes(x))); await shot('phone_' + m);
  }
  // 센서 값 무시 (사용자 2026-12-27): 회색 "무시"·"--"·회색 점, 붉은색·파란 테두리·'없음'·'오류' 없음
  await mode('ignore'); await open(); t = await text();
  check('ignore: 무시 2개, 없음·오류 없음', (t.match(/무시/g) || []).length === 2 && !/없음|오류/.test(t));
  check('ignore: 점·글자에 붉은색·예열 없음', await js("!document.querySelector('.t .x,.t .e,.t .warm,.t .danger,#sens .danger')"));
  const units = () => js("[...document.querySelectorAll('.t')].filter(b=>/VOC|NOx/.test(b.innerText)).every(b=>b.children[1].textContent==='지수')");
  for (const m of ['normal', 'alert', 'warmup', 'null']) { await mode(m); await open(); check(`${m}: VOC·NOx 단위 지수`, await units()); }
  await mode('missing'); await open();
  check('없음 = 붉은 글자와 붉은 X', await js("document.querySelectorAll('#sens .danger').length===2&&document.querySelectorAll('.n b.x').length===1"));
  await size(320, 640);
  await mode('alert'); await open(); check('320px 경고: 칸 안에 들어감', await js("[...document.querySelectorAll('.t')].every(b=>b.scrollWidth<=b.clientWidth)"));
  await size(390, 844);
  await mode('null'); await pick('CO2'); check('null 그래프: 오류 없음', errors.length === 0);
  await mode('down'); await open(); await sleep(3000);
  t = await text(); check('처음부터 끊김', t.includes('연결 끊김') && t.includes('값을 받지 못함')); await shot('phone_never');
  await mode('ap'); await open('/'); check('설정 모드 "/" = 설정 페이지', (await js('document.body.innerText')).includes('Wi-Fi 설정'));
  await js("document.querySelector('a').click()"); await sleep(3000); check('설정 모드 링크 → 측정값', /연결됨[\s\S]*\d+초 전/.test(await text()));

  // 화면이 안 보이면 멈춤 (document.hidden 흉내)
  await js("Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});document.dispatchEvent(new Event('visibilitychange'))");
  await sleep(500); const h0 = await count(); await sleep(6000); const h1 = await count();
  check('안 보이면 요청 없음', h0['/api/status'] === h1['/api/status']);
  await js("Object.defineProperty(document,'hidden',{configurable:true,get:()=>false});document.dispatchEvent(new Event('visibilitychange'))");
  await sleep(800); check('다시 보이면 바로 갱신', (await count())['/api/status'] > h1['/api/status']);
  check('다른 주소 요청 없음', urls.every(u => u.startsWith(BASE + '/') || u.startsWith('data:')));
  check('스크립트·CSP 오류 없음', errors.length === 0, errors.join(' | '));
  console.log(`  페이지를 열고 첫 값까지 가장 느린 것 ${slow} ms`);
  await send('Browser.close');
} finally { br.kill(); }
console.log(bad ? `실패 ${bad}개` : '모두 통과');
process.exit(bad ? 1 : 0);
