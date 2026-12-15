"""추적 그림 생성기: spec 문서 → trace-graph.html (자체 완결, 외부 라이브러리 없음).

실행: python docs/spec/gen_trace_graph.py   (파이썬 표준 라이브러리만)

읽는 것
- requirements.md: REQ 표 행 (영역 1~9 = 유효, 10 = 폐기), 주제 표, 주제별 트리의 짧은 요약
- design.md·fabrication.md: `### DES-...` 절 (제목 = 요약, "— 상태")
- decisions.md: `### DEC-...` 절 ("(폐기)" 표시)
- traceability.md: REQ 행의 DES·DEC·코드·시험·VER·상태 칸

연결 = 추적표 칸 + 각 절·행 본문에 나오는 ID (범위 `REQ-HW-08~19`, 목록 `REQ-HW-03·13` 펼침).
경고: 연결 없는 노드 (고아), 정의 없는 ID 참조 (깨진 ID).
"""
import html
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'trace-graph.html')

AREAS = [('SYS', '시스템'), ('SEN', '센서'), ('PWR', '전원'), ('HW', '하드웨어·케이스'),
         ('FAB', '제작 규칙'), ('UI', '화면·터치'), ('NET', '네트워크·API'), ('SEC', '보안'),
         ('ST', 'Edge 드라이버'), ('DATA', '데이터'), ('PCB', 'PCB판')]
AREA_NAME = dict(AREAS)
KIND_COL = {'REQ': 0, 'DES': 1, 'DEC': 2, 'VER': 3}

ID_RE = re.compile(r'\b(REQ|DES|DEC|VER)-([A-Z]+)-(\d{2})((?:[~·–]\d{2})*)')


def read(name):
    with open(os.path.join(HERE, name), encoding='utf-8') as f:
        return f.read()


def ids_in(text):
    """본문의 ID를 펼쳐 돌려줌. `REQ-HW-08~19` → 08..19, `REQ-HW-03·13` → 03, 13."""
    out = []
    for m in ID_RE.finditer(text):
        kind, area, first, rest = m.groups()
        nums = [int(first)]
        for sep, n in re.findall(r'([~·–])(\d{2})', rest):
            n = int(n)
            if sep in '~–':
                nums += list(range(nums[-1] + 1, n + 1))
            else:
                nums.append(n)
        out += ['%s-%s-%02d' % (kind, area, n) for n in nums]
    return out


def slug(h):
    return re.sub(r'[^\w\- ]', '', h.strip().lower()).replace(' ', '-')


def clean(t):
    t = re.sub(r'\[\^[^\]]+\]', '', t)
    t = t.replace('<br>', '\n')
    t = re.sub(r'\*\*([^*]+)\*\*', r'\1', t)
    return t.strip()


def short(t, n=22):
    t = clean(t).split('\n')[0]
    t = re.sub(r'\s*\([^)]*\)\s*$', '', t)
    return t if len(t) <= n else t[:n - 1].rstrip() + '…'


TEMPLATE = r'''<!DOCTYPE html>
<html lang="ko">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>추적 그림 — REQ · DES · DEC · VER</title>
<!-- 생성: docs/spec/gen_trace_graph.py (직접 고치지 말 것) -->
<style>
:root{--bg:#fafaf8;--fg:#1f2328;--mut:#6b7078;--line:#d9dbe0;--card:#fff;--panel:#f2f3f5;
--req:#2f6fd0;--des:#1f8a5b;--dec:#b5651d;--ver:#7a4cc2;--hl:#ffe9a8;--dep:#a0a4ab;--edge:#8a8f98;
font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR","Pretendard",system-ui,sans-serif;}
@media (prefers-color-scheme:dark){:root{--bg:#15171a;--fg:#e6e8eb;--mut:#9aa0a8;--line:#30343a;--card:#1d2024;--panel:#22262b;
--req:#6ea2ff;--des:#4fc28d;--dec:#e39a52;--ver:#b08cf0;--hl:#5a4a12;--dep:#6c7178;--edge:#8f96a0;}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font-size:13px}
header{position:sticky;top:0;z-index:5;display:flex;flex-wrap:wrap;gap:8px 14px;align-items:center;padding:8px 14px;
background:var(--panel);border-bottom:1px solid var(--line)}
header h1{font-size:15px;margin:0 6px 0 0}
header input[type=search]{width:220px;padding:4px 8px;border:1px solid var(--line);border-radius:6px;background:var(--card);color:var(--fg)}
header label{color:var(--mut);white-space:nowrap}
header button{padding:3px 9px;border:1px solid var(--line);border-radius:6px;background:var(--card);color:var(--fg);cursor:pointer}
header .seg button.on{background:var(--req);color:#fff;border-color:var(--req)}
#stat{color:var(--mut);margin-left:auto}
main{display:flex;align-items:flex-start}
#wrap{position:relative;flex:1;display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:0 34px;padding:10px 14px 60px}
svg#lines{position:absolute;left:0;top:0;pointer-events:none;overflow:visible}
.col h2{font-size:13px;margin:0 0 6px;padding:4px 6px;border-bottom:2px solid var(--k);color:var(--k)}
.col[data-k=REQ]{--k:var(--req)}.col[data-k=DES]{--k:var(--des)}.col[data-k=DEC]{--k:var(--dec)}.col[data-k=VER]{--k:var(--ver)}
.grp{margin:0 0 6px}
.gh{cursor:pointer;user-select:none;padding:3px 6px;border-radius:5px;color:var(--mut);font-weight:600}
.gh:hover{background:var(--panel)}
.gh .n{font-weight:400;margin-left:4px}
.gh.hl{background:var(--hl);color:var(--fg)}
.grp.closed .items{display:none}
.node{position:relative;margin:2px 0 2px 8px;padding:3px 7px;border:1px solid var(--line);border-left:3px solid var(--k);
border-radius:5px;background:var(--card);cursor:pointer;line-height:1.3;transition:opacity .12s}
.node b{display:block;font-size:11.5px;color:var(--k);font-weight:700}
.node span{display:block;font-size:12px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.node.dep{border-left-color:var(--dep);opacity:.7}.node.dep b{color:var(--dep)}
.dim .node:not(.on1):not(.on2):not(.on0){opacity:.18}
.dim .gh:not(.hl){opacity:.35}
.node.on0{outline:2px solid var(--k);background:var(--hl)}
.node.on1{background:var(--hl)}
.node.on2{border-style:dashed}
.hide{display:none!important}
aside{position:sticky;top:45px;width:360px;max-height:calc(100vh - 45px);overflow:auto;padding:12px 14px;
border-left:1px solid var(--line);background:var(--panel)}
aside h3{margin:0 0 2px;font-size:15px}
aside .meta{color:var(--mut);margin-bottom:8px}
aside pre{white-space:pre-wrap;word-break:break-word;font:inherit;margin:6px 0;background:var(--card);padding:8px;border-radius:6px;border:1px solid var(--line)}
aside .rel a{display:inline-block;margin:2px 4px 2px 0;padding:1px 6px;border-radius:4px;background:var(--card);border:1px solid var(--line);
color:var(--fg);text-decoration:none;font-size:12px;cursor:pointer}
aside a.src{color:var(--req)}
aside .warn li{color:var(--dec)}
.help{color:var(--mut);line-height:1.6}
</style>
</head>
<body>
<header>
  <h1>추적 그림</h1>
  <input id="q" type="search" placeholder="ID·단어 검색 (예: HW-08, 점퍼)">
  <span class="seg">REQ 묶음 <button id="byArea" class="on">영역별</button><button id="byTopic">주제별</button></span>
  <label><input id="showDep" type="checkbox"> 폐기 보기</label>
  <label><input id="onlyRel" type="checkbox" checked> 고정하면 관련만</label>
  <button id="openAll">모두 펴기</button><button id="closeAll">모두 접기</button>
  <span id="stat"></span>
</header>
<main>
  <div id="wrap">
    <svg id="lines"></svg>
    <div class="col" data-k="REQ"><h2>REQ 요구사항</h2><div class="body"></div></div>
    <div class="col" data-k="DES"><h2>DES 설계 (DES-FAB 포함)</h2><div class="body"></div></div>
    <div class="col" data-k="DEC"><h2>DEC 결정</h2><div class="body"></div></div>
    <div class="col" data-k="VER"><h2>VER 검증 (방법 · 시험)</h2><div class="body"></div></div>
  </div>
  <aside id="side"></aside>
</main>
<script>
const D=/*__DATA__*/null;
const COL={REQ:0,DES:1,DEC:2,VER:3};
const N={},ADJ={};
D.nodes.forEach(n=>{N[n.id]=n;ADJ[n.id]=new Set();});
D.edges.forEach(([a,b])=>{ADJ[a].add(b);ADJ[b].add(a);});
const AREA=Object.fromEntries(D.areas);
let reqMode='area',pinned=null,hover=null;
const el={},grpOf={};
const $=s=>document.querySelector(s);

function groupsFor(kind){
  const list=D.nodes.filter(n=>n.kind===kind);
  if(kind==='REQ'&&reqMode==='topic'){
    const g=D.topics.map(t=>({key:'t:'+t.name,name:t.name,items:t.members.filter(id=>N[id]).map(id=>N[id])}));
    const rest=list.filter(n=>!n.topic);
    if(rest.length)g.push({key:'t:폐기',name:'폐기 (주제 없음)',items:rest});
    return g;
  }
  return D.areas.map(([a,nm])=>({key:kind+':'+a,name:a+' '+nm,items:list.filter(n=>n.area===a)})).filter(g=>g.items.length);
}
function build(){
  for(const k of Object.keys(COL)){
    const body=document.querySelector(`.col[data-k=${k}] .body`);
    body.innerHTML='';
    for(const g of groupsFor(k)){
      const gd=document.createElement('div');gd.className='grp';gd.dataset.key=g.key;
      const gh=document.createElement('div');gh.className='gh';
      gh.innerHTML=`<span class="arr">▾</span> ${esc(g.name)}<span class="n"></span>`;
      gh.onclick=()=>{gd.classList.toggle('closed');refresh();};
      const it=document.createElement('div');it.className='items';
      for(const n of g.items){
        const d=document.createElement('div');d.className='node'+(n.deprecated?' dep':'');d.dataset.id=n.id;
        d.innerHTML=`<b>${n.id}</b><span>${esc(n.title||'')}</span>`;
        d.title=(n.text||'').slice(0,200);
        d.onmouseenter=()=>{if(!pinned){hover=n.id;mark();}};
        d.onmouseleave=()=>{if(!pinned){hover=null;mark();}};
        d.onclick=e=>{e.stopPropagation();pin(n.id);};
        it.appendChild(d);el[n.id]=d;grpOf[n.id]=gd;
      }
      gd.append(gh,it);body.appendChild(gd);
    }
  }
  refresh();
}
function esc(s){return String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));}
function related(id){
  const c0=COL[N[id].kind],s1=new Set(ADJ[id]),s2=new Set();
  for(const x of s1){const dx=Math.abs(COL[N[x].kind]-c0);
    for(const y of ADJ[x]){if(y!==id&&!s1.has(y)&&Math.abs(COL[N[y].kind]-c0)>dx)s2.add(y);}}
  return {s1,s2};
}
function visibleBase(n){
  if(n.deprecated&&!$('#showDep').checked)return false;
  const q=$('#q').value.trim().toLowerCase();
  if(q&&!(n.id.toLowerCase().includes(q)||(n.title||'').toLowerCase().includes(q)||(n.text||'').toLowerCase().includes(q)))return false;
  return true;
}
function refresh(){
  const q=$('#q').value.trim();
  let rel=null;
  if(pinned&&$('#onlyRel').checked){const r=related(pinned);rel=new Set([pinned,...r.s1,...r.s2]);}
  let shown=0;
  for(const n of D.nodes){
    const ok=rel?(rel.has(n.id)&&(!n.deprecated||$('#showDep').checked||n.id===pinned)):visibleBase(n);
    el[n.id].classList.toggle('hide',!ok);if(ok)shown++;
  }
  document.querySelectorAll('.grp').forEach(g=>{
    const items=[...g.querySelectorAll('.node')],vis=items.filter(x=>!x.classList.contains('hide'));
    g.classList.toggle('hide',vis.length===0);
    if((q||rel)&&vis.length)g.classList.remove('closed');
    g.querySelector('.n').textContent=vis.length===items.length?items.length:`${vis.length}/${items.length}`;
    g.querySelector('.arr').textContent=g.classList.contains('closed')?'▸':'▾';
  });
  $('#stat').textContent=`보이는 노드 ${shown} / ${D.nodes.length} · 연결 ${D.edges.length} · 경고 ${D.warnings.length}`;
  mark();
}
function anchor(id){
  const e=el[id];if(e.classList.contains('hide'))return null;
  const g=grpOf[id];if(g.classList.contains('hide'))return null;
  return g.classList.contains('closed')?g.querySelector('.gh'):e;
}
function mark(){
  const cur=pinned||hover,wrap=$('#wrap');
  document.querySelectorAll('.on0,.on1,.on2,.gh.hl').forEach(x=>x.classList.remove('on0','on1','on2','hl'));
  const svg=$('#lines');svg.innerHTML='';
  wrap.classList.toggle('dim',!!cur);
  if(!cur){return;}
  const {s1,s2}=related(cur);
  el[cur].classList.add('on0');
  s1.forEach(x=>{el[x].classList.add('on1');const g=grpOf[x];if(g.classList.contains('closed'))g.querySelector('.gh').classList.add('hl');});
  s2.forEach(x=>{el[x].classList.add('on2');const g=grpOf[x];if(g.classList.contains('closed'))g.querySelector('.gh').classList.add('hl');});
  const W=wrap.getBoundingClientRect();
  svg.setAttribute('width',W.width);svg.setAttribute('height',W.height);
  const P=(a,b,dash)=>{
    const ea=anchor(a),eb=anchor(b);if(!ea||!eb)return;
    const ra=ea.getBoundingClientRect(),rb=eb.getBoundingClientRect();
    let x1,x2,y1=ra.top+ra.height/2-W.top,y2=rb.top+rb.height/2-W.top,d;
    if(Math.abs(ra.left-rb.left)<5){x1=ra.left-W.left;x2=rb.left-W.left;const bx=x1-24;d=`M${x1},${y1} C${bx},${y1} ${bx},${y2} ${x2},${y2}`;}
    else{const lr=ra.left<rb.left;x1=(lr?ra.right:ra.left)-W.left;x2=(lr?rb.left:rb.right)-W.left;const m=(x1+x2)/2;d=`M${x1},${y1} C${m},${y1} ${m},${y2} ${x2},${y2}`;}
    const p=document.createElementNS('http://www.w3.org/2000/svg','path');
    p.setAttribute('d',d);p.setAttribute('fill','none');p.setAttribute('stroke','var(--edge)');
    p.setAttribute('stroke-width',dash?1:1.6);if(dash)p.setAttribute('stroke-dasharray','4 3');p.setAttribute('opacity',dash?.6:.9);
    svg.appendChild(p);
  };
  s1.forEach(x=>P(cur,x,false));
  s1.forEach(x=>ADJ[x].forEach(y=>{if(s2.has(y))P(x,y,true);}));
}
function pin(id){
  pinned=id;hover=null;refresh();detail(id);
  el[id].scrollIntoView({block:'nearest',behavior:'smooth'});
}
function unpin(){pinned=null;refresh();home();}
function detail(id){
  const n=N[id],{s1,s2}=related(id);
  const by={REQ:[],DES:[],DEC:[],VER:[]};[...s1].sort().forEach(x=>by[N[x].kind].push(x));
  const kindName={REQ:'요구사항',DES:'설계',DEC:'결정',VER:'검증'};
  let h=`<h3>${n.id}${n.deprecated?' (폐기)':''}</h3><div class="meta">${kindName[n.kind]} · ${n.area} ${esc(AREA[n.area]||'')}${n.topic?' · 주제 '+esc(n.topic):''}</div>`;
  h+=`<div><b>${esc(n.text||n.title)}</b></div>`;
  if(n.status)h+=`<div class="meta">상태: ${esc(n.status)}</div>`;
  if(n.extra)h+=`<pre>${esc(n.extra)}</pre>`;
  h+=`<div><a class="src" href="${esc(n.src)}" target="_blank">출처 문서: ${esc(n.src)}</a></div>`;
  h+=`<h4>직접 연결 ${s1.size}</h4>`;
  for(const k of Object.keys(by))if(by[k].length)h+=`<div class="rel"><span class="meta">${k}</span> ${by[k].map(x=>`<a data-id="${x}">${x}</a>`).join('')}</div>`;
  if(s2.size)h+=`<div class="meta">한 단계 더 (점선): ${s2.size}</div>`;
  h+=`<p class="help">Esc 또는 빈 곳 클릭 = 고정 풀기</p>`;
  $('#side').innerHTML=h;
  $('#side').querySelectorAll('a[data-id]').forEach(a=>a.onclick=()=>pin(a.dataset.id));
}
function home(){
  const c={REQ:0,DES:0,DEC:0,VER:0};D.nodes.forEach(n=>c[n.kind]++);
  let h=`<h3>사용법</h3><p class="help">마우스를 올리면 직접 연결 (실선)과 한 단계 더 (점선, REQ → DES → DEC 방향)이 강조됩니다. 클릭하면 고정하고 이 칸에 전문을 보여 줍니다. 접힌 묶음은 제목이 노랗게 표시됩니다.</p>`;
  h+=`<p class="meta">REQ ${c.REQ} · DES ${c.DES} · DEC ${c.DEC} · VER ${c.VER} · 연결 ${D.edges.length}</p>`;
  h+=`<p class="meta">연결 근거: traceability.md 표 칸 + 각 문서 본문에 나온 ID</p>`;
  h+=`<h4>생성 경고 ${D.warnings.length}</h4><ul class="warn">${D.warnings.map(w=>`<li>${esc(w)}</li>`).join('')||'<li>없음</li>'}</ul>`;
  $('#side').innerHTML=h;
}
$('#q').oninput=()=>{pinned=null;refresh();if(!pinned)home();};
$('#showDep').onchange=refresh;$('#onlyRel').onchange=refresh;
$('#byArea').onclick=()=>{reqMode='area';$('#byArea').classList.add('on');$('#byTopic').classList.remove('on');build();};
$('#byTopic').onclick=()=>{reqMode='topic';$('#byTopic').classList.add('on');$('#byArea').classList.remove('on');build();};
$('#openAll').onclick=()=>{document.querySelectorAll('.grp').forEach(g=>g.classList.remove('closed'));refresh();};
$('#closeAll').onclick=()=>{document.querySelectorAll('.grp').forEach(g=>g.classList.add('closed'));refresh();};
document.addEventListener('keydown',e=>{if(e.key==='Escape')unpin();});
$('#wrap').addEventListener('click',e=>{if(!e.target.closest('.node,.gh'))unpin();});
window.addEventListener('resize',mark);
build();home();
</script>
</body>
</html>
'''


nodes = {}   # id -> dict
refs = {}    # id -> set(ids mentioned in its text)


def add(nid, **kw):
    kw.setdefault('deprecated', False)
    kw['id'] = nid
    kw['kind'] = nid.split('-')[0]
    kw['area'] = nid.split('-')[1]
    nodes[nid] = kw
    refs.setdefault(nid, set())


def sections(text, level_re):
    """`### ID 제목` 절을 (id, 제목, 본문, 제목 줄) 로 나눔. 다음 ##/### 제목까지."""
    out = []
    heads = list(re.finditer(r'^(#{2,3}) (.+)$', text, re.M))
    for i, h in enumerate(heads):
        m = re.match(level_re, h.group(2))
        if h.group(1) != '###' or not m:
            continue
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        body = text[h.end():end]
        out.append((m.group(1), h.group(2)[len(m.group(1)):].strip(), body, h.group(2)))
    return out


# ---------- REQ ----------
req_md = read('requirements.md')
short_req = dict(re.findall(r'\["`(REQ-[A-Z]+-\d{2})\n([^`]+)`"\]', req_md))
cur_area_slug = None
deprecated_zone = False
for line in req_md.split('\n'):
    h = re.match(r'^## (.+)$', line)
    if h:
        cur_area_slug = slug(h.group(1))
        deprecated_zone = h.group(1).startswith('10.')
        continue
    m = re.match(r'^\| (REQ-[A-Z]+-\d{2}) \|(.*)\|\s*$', line)
    if not m:
        continue
    cells = [c.strip() for c in m.group(2).split('|')]
    rid = m.group(1)
    text = clean(cells[0])
    if deprecated_zone:
        add(rid, title=short(text), text=text, deprecated=True,
            extra='대체: %s\n출처: %s' % (clean(cells[1]), clean(cells[2]) if len(cells) > 2 else ''),
            src='requirements.md#' + cur_area_slug)
    else:
        add(rid, title=short_req.get(rid, short(text)), text=text,
            extra='수용 기준·검증: %s\n출처: %s' % (clean(cells[1]), clean(cells[2]) if len(cells) > 2 else ''),
            src='requirements.md#' + cur_area_slug)
    refs[rid] |= set(ids_in(line)) - {rid}

# 주제 표
topics = []
tsec = req_md.split('### 주제 → 요구사항')[1].split('\n## ')[0]
for m in re.finditer(r'^\| ([^|]+) \| (\d+) \| ([^|]+) \| ([^|]+) \|$', tsec, re.M):
    name, _, desc, spec = [x.strip() for x in m.groups()]
    if name == '주제':
        continue
    members = []
    for part in spec.split(' · '):
        area, ids = part.split(' ', 1)
        if ids == '전체':
            members += [n for n in nodes if n.startswith('REQ-%s-' % area) and not nodes[n]['deprecated']]
        else:
            members += ids_in('REQ-%s-%s' % (area, ids))
    topics.append({'name': name, 'desc': desc, 'members': members})
    for r in members:
        if r in nodes:
            nodes[r]['topic'] = name

# ---------- DES ----------
for fname in ('design.md', 'fabrication.md'):
    text = read(fname)
    for did, title, body, head in sections(text, r'(DES-[A-Z]+-\d{2})'):
        name, _, status = title.partition(' — ')
        add(did, title=short(name, 26), text=name.strip(), status=status.strip(),
            extra=clean(body)[:4000], src='%s#%s' % (fname, slug(head)),
            deprecated='폐기' in status)
        refs[did] |= set(ids_in(body)) - {did}

# ---------- DEC ----------
dec_md = read('decisions.md')
for cid, title, body, head in sections(dec_md, r'(DEC-[A-Z]+-\d{2})'):
    dep = '(폐기)' in title
    name = title.replace('(폐기)', '').strip()
    add(cid, title=short(name, 26), text=name, status='폐기' if dep else '',
        extra=clean(body)[:4000], src='decisions.md#' + cid.lower(), deprecated=dep)
    refs[cid] |= set(ids_in(body)) - {cid}

# ---------- 추적표 → VER ----------
tr_md = read('traceability.md')
cur = None
for line in tr_md.split('\n'):
    h = re.match(r'^## (.+)$', line)
    if h:
        cur = slug(h.group(1))
    m = re.match(r'^\| (REQ-[A-Z]+-\d{2}) \|(.*)\|\s*$', line)
    if not m:
        continue
    rid = m.group(1)
    c = [x.strip() for x in m.group(2).split('|')]
    if len(c) < 6:
        continue
    des, dec, code, test, ver, status = c[:6]
    if rid in nodes:
        nodes[rid]['status'] = clean(status)
    refs.setdefault(rid, set())
    refs[rid] |= set(ids_in(des + ' ' + dec)) - {rid}
    vm = re.search(r'(VER-[A-Z]+-\d{2})\s*(\(([^)]*)\))?', ver)
    if vm:
        vid = vm.group(1)
        method = vm.group(3) or ''
        add(vid, title=short('[%s] %s' % (method, clean(test) if clean(test) not in ('—', '', method) else clean(code)), 24),
            text='%s 검증 (방법 %s)' % (rid, method),
            extra='코드: %s\n시험: %s\n방법: %s' % (clean(code), clean(test), method),
            status=clean(status), src='traceability.md#' + cur,
            deprecated=nodes.get(rid, {}).get('deprecated', False) or status.startswith('폐기'))
        refs[rid].add(vid)

# ---------- 연결·경고 ----------
edges = set()
broken = {}
for a, bs in refs.items():
    for b in bs:
        if b not in nodes:
            broken.setdefault(b, set()).add(a)
            continue
        if a != b:
            edges.add(tuple(sorted((a, b))))
deg = {n: 0 for n in nodes}
for a, b in edges:
    deg[a] += 1
    deg[b] += 1
orphans = sorted(n for n, d in deg.items() if d == 0 and not nodes[n]['deprecated'])

warnings = []
for b in sorted(broken):
    warnings.append('깨진 ID %s ← %s' % (b, ', '.join(sorted(broken[b]))))
for o in orphans:
    warnings.append('고아 노드 %s (연결 없음)' % o)

data = {
    'nodes': [nodes[k] for k in sorted(nodes, key=lambda n: (KIND_COL[n.split('-')[0]],
                                                              [a for a, _ in AREAS].index(n.split('-')[1])
                                                              if n.split('-')[1] in AREA_NAME else 99, n))],
    'edges': sorted(edges),
    'areas': AREAS,
    'topics': topics,
    'warnings': warnings,
}
payload = json.dumps(data, ensure_ascii=False).replace('</', '<\\/')

with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
    f.write(TEMPLATE.replace('/*__DATA__*/null', payload))

kinds = {}
for n in nodes.values():
    kinds[n['kind']] = kinds.get(n['kind'], 0) + 1
print('노드 %d (%s), 연결 %d, 경고 %d (깨진 ID %d, 고아 %d) → %s' % (
    len(nodes), ', '.join('%s %d' % kv for kv in sorted(kinds.items(), key=lambda kv: KIND_COL[kv[0]])),
    len(edges), len(warnings), len(broken), len(orphans), os.path.relpath(OUT)))
for w in warnings:
    print('  경고:', w)
