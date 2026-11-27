#pragma once

#include <pgmspace.h>

// Web UI assets served by web_api.cpp:
//   /style.css  shared stylesheet
//   /           main remote page
// The /learn page lives in web_learn.h.

static const char kStyleCss[] PROGMEM = R"CSS(
:root{color-scheme:light dark;--bg:#f5f6f8;--card:#fff;--fg:#1c2230;--mut:#667085;
--acc:#2563eb;--accfg:#fff;--bad:#c62828;--ok:#2e7d32;--bd:#e3e6eb;--hl:#fde68a}
@media(prefers-color-scheme:dark){:root{--bg:#101318;--card:#191d25;--fg:#e7e9ee;
--mut:#98a2b3;--acc:#4f86f7;--bd:#2b313d;--bad:#ef5350;--ok:#66bb6a;--hl:#a16207}}
*{box-sizing:border-box}
body{margin:0;font:16px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--fg)}
header{display:flex;justify-content:space-between;align-items:baseline;gap:1rem;padding:1rem 1.25rem;flex-wrap:wrap}
h1{font-size:1.25rem;margin:0}h2{font-size:1rem;margin:0 0 .75rem}
p{margin:.5rem 0}
#st{color:var(--mut);font-size:.85rem}
.nav{color:var(--acc);text-decoration:none;font-weight:600}
main{max-width:720px;margin:0 auto;padding:0 1rem 2rem;display:grid;gap:1rem}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:1rem}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:.5rem}
.code{display:flex}
button{font:inherit;border:0;border-radius:8px;cursor:pointer;padding:.7rem .9rem}
button:disabled{opacity:.5;cursor:wait}
.send{flex:1;background:var(--acc);color:var(--accfg);border-radius:8px 0 0 8px;text-align:left;
overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.del{background:transparent;color:var(--mut);border:1px solid var(--bd);border-left:0;border-radius:0 8px 8px 0;padding:.7rem}
.del:hover{color:var(--bad)}
form,.row{display:flex;gap:.5rem;flex-wrap:wrap;margin-top:.75rem}
form{margin-top:0}
input[type=text],input:not([type]){flex:1;min-width:12rem;font:inherit;padding:.65rem .75rem;border:1px solid var(--bd);
border-radius:8px;background:var(--bg);color:var(--fg)}
.pri{background:var(--acc);color:var(--accfg)}.sec{background:transparent;border:1px solid var(--bd);color:var(--fg)}
.mut{color:var(--mut)}.ok{color:var(--ok)}.bad{color:var(--bad)}
#lm{margin:.75rem 0 0;min-height:1.4em}
.pw{display:grid;grid-template-columns:1fr 1fr;gap:.75rem}
.big{font-size:1.75rem;font-weight:700;letter-spacing:.05em;padding:1.75rem 0;border-radius:12px;color:#fff}
.on{background:#2e7d32}.off{background:#c62828}
.big:disabled{opacity:.35;cursor:not-allowed}
#pwh{margin:.75rem 0 0}
#pwh a{color:var(--acc);cursor:pointer;text-decoration:underline}
.seg{display:flex;gap:.5rem;flex-wrap:wrap;margin:.5rem 0}
.seg label{flex:1;min-width:8rem;border:1px solid var(--bd);border-radius:8px;padding:.65rem .75rem;cursor:pointer}
.seg label:has(input:checked){border-color:var(--acc);outline:1px solid var(--acc)}
.prog{display:grid;grid-template-columns:1fr 1fr;gap:.75rem;text-align:center}
.prog div{border:1px solid var(--bd);border-radius:10px;padding:.75rem}
.prog b{font-size:2rem;font-variant-numeric:tabular-nums}
.tw{overflow-x:auto}
table{width:100%;border-collapse:collapse;margin-top:.75rem;font-size:.9rem}
th,td{text-align:left;padding:.4rem .5rem;border-bottom:1px solid var(--bd);white-space:nowrap}
th{color:var(--mut);font-weight:600}
td.l-on{color:var(--ok);font-weight:700}td.l-off{color:var(--bad);font-weight:700}
code{font:13px/1.5 ui-monospace,SFMono-Regular,Consolas,monospace}
.hl{background:var(--hl);border-radius:3px}
#toast{position:fixed;left:50%;bottom:1.25rem;transform:translateX(-50%);background:var(--fg);color:var(--bg);
padding:.6rem 1rem;border-radius:8px;opacity:0;transition:opacity .2s;pointer-events:none}
#toast.show{opacity:.95}#toast.err{background:var(--bad);color:#fff}
)CSS";

static const char kIndexHtml[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>IR Remote</title>
<link rel="stylesheet" href="/style.css">
</head><body>
<header><h1>IR Remote</h1><a class="nav" href="/learn">Learn AC power &rarr;</a></header>
<main>
<p id="st">connecting&hellip;</p>
<section class="card"><h2>AC power</h2>
<div class="pw"><button id="pon" class="big on" disabled>ON</button>
<button id="poff" class="big off" disabled>OFF</button></div>
<p id="pwh" class="mut" hidden></p></section>
<section class="card"><h2>Saved codes</h2>
<div id="codes" class="grid"></div>
<p id="empty" class="mut" hidden>No saved codes yet. Learn one below.</p></section>
<section class="card"><h2>Learn a single code</h2>
<form id="lf"><input id="ln" placeholder="name, e.g. ac_cool_24" pattern="[a-z0-9_\-]{1,24}"
 title="1-24 chars: a-z 0-9 _ -" required autocapitalize="none" autocomplete="off">
<button class="pri" id="lb">Learn</button><button type="button" class="sec" id="lc" hidden>Cancel</button></form>
<p id="lm" class="mut"></p></section>
</main>
<div id="toast"></div>
<script>
const $=s=>document.querySelector(s);
// Saved-code names the big power buttons send.
const PWR={pon:'ac_on',poff:'ac_off'};
function updatePower(names){const miss=[];
 for(const[id,n]of Object.entries(PWR)){const b=$('#'+id);const has=names.has(n);b.disabled=!has;
  b.onclick=has?()=>send(n,b):null;if(!has)miss.push(n)}
 const h=$('#pwh');h.hidden=!miss.length;if(!miss.length)return;
 h.replaceChildren('Not learned yet. ');
 const a=document.createElement('a');a.textContent='Learn AC power';a.href='/learn';
 h.append(a,' to enable these buttons.')}
async function api(p,o={}){const r=await fetch(p,o);const j=await r.json().catch(()=>({}));
 if(!r.ok)throw new Error(j.error||r.statusText);return j}
function toast(m,err){const t=$('#toast');t.textContent=m;t.className=err?'show err':'show';
 clearTimeout(t._h);t._h=setTimeout(()=>t.className='',2500)}
async function loadCodes(){try{const j=await api('/api/codes');const box=$('#codes');box.replaceChildren();
 $('#empty').hidden=j.codes.length>0;updatePower(new Set(j.codes.map(c=>c.name)));
 for(const c of j.codes){const d=document.createElement('div');d.className='code';
  const b=document.createElement('button');b.className='send';b.textContent=c.name.replace(/_/g,' ');
  b.title=c.summary;b.onclick=()=>send(c.name,b);
  const x=document.createElement('button');x.className='del';x.textContent='×';
  x.title='Delete '+c.name;x.setAttribute('aria-label','Delete '+c.name);x.onclick=()=>del(c.name);
  d.append(b,x);box.append(d)}}catch(e){toast(e.message,1)}}
async function send(n,b){b.disabled=true;try{await api('/api/send?name='+encodeURIComponent(n),{method:'POST'});
 toast('Sent '+n)}catch(e){toast(e.message,1)}finally{b.disabled=false}}
async function del(n){if(!confirm('Delete "'+n+'"?'))return;
 try{await api('/api/codes?name='+encodeURIComponent(n),{method:'DELETE'});toast('Deleted '+n);loadCodes()}
 catch(e){toast(e.message,1)}}
$('#lf').onsubmit=async e=>{e.preventDefault();const n=$('#ln').value.trim().toLowerCase();
 try{await api('/api/learn?name='+encodeURIComponent(n),{method:'POST'});pollLearn()}
 catch(err){$('#lm').textContent=err.message;$('#lm').className='bad'}};
$('#lc').onclick=()=>api('/api/learn/cancel',{method:'POST'}).catch(()=>{});
async function pollLearn(){let s;try{s=await api('/api/learn')}catch(e){setTimeout(pollLearn,1000);return}
 const m=$('#lm');$('#lb').disabled=s.active;$('#lc').hidden=!s.active;
 if(s.active){m.textContent='Point the remote at the device and press the button… ('+
  Math.ceil(s.remaining_ms/1000)+' s)';m.className='mut';setTimeout(pollLearn,400)}
 else{m.textContent=s.message;m.className=s.ok?'ok':'bad';if(s.ok){$('#ln').value='';loadCodes()}}}
async function loadStatus(){try{const s=await api('/api/status');
 $('#st').textContent=s.ssid+' · '+s.clients+' connected · '+s.codes+' codes'}catch(e){$('#st').textContent='offline'}}
loadCodes();loadStatus();setInterval(loadStatus,10000);
</script></body></html>)HTML";
