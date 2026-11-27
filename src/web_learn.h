#pragma once

#include <pgmspace.h>

// /learn page: captures 5 ON + 5 OFF presses of the AC remote's power button,
// checks they match, and saves them as ac_on / ac_off.
//
// Flow: the page polls /api/captures for new frames. Identical frames are
// grouped; the first group is labelled by what the remote showed before the
// first press, the second group gets the opposite label. Frames that match
// neither group are flagged as mismatches, with differing bytes highlighted.
static const char kLearnHtml[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Learn AC power</title>
<link rel="stylesheet" href="/style.css">
</head><body>
<header><h1>Learn AC power</h1><a class="nav" href="/">&larr; Remote</a></header>
<main>

<section class="card" id="setup"><h2>1. Before you start</h2>
<p>Hold the AC remote about 0.5 m from the ESP32's IR module. Look at the remote's display. Right now it shows:</p>
<div class="seg">
<label><input type="radio" name="pre" value="OFF" checked> OFF or blank</label>
<label><input type="radio" name="pre" value="ON"> ON (mode/temp shown)</label></div>
<p class="mut">You'll press <b>On/Off</b> about 10 times: 5 presses that switch ON and 5 that switch OFF.
Wait for each press to appear in the list before pressing again.</p>
<div class="row"><button class="pri" id="start">Start learning</button></div></section>

<section class="card" id="run" hidden><h2>2. Press On/Off</h2>
<div class="prog"><div><b id="con">0</b>/5<br><span class="ok">ON</span></div>
<div><b id="coff">0</b>/5<br><span class="bad">OFF</span></div></div>
<p id="next" class="mut"></p>
<div class="tw"><table><thead><tr><th>#</th><th>Read as</th><th>Code</th><th>Checksum</th></tr></thead>
<tbody id="rows"></tbody></table></div>
<div class="row"><button class="sec" id="finish">Finish now</button>
<button class="sec" id="restart">Start over</button></div></section>

<section class="card" id="result" hidden><h2>3. Analysis</h2>
<div id="summary"></div>
<div class="row"><button class="pri" id="save" hidden>Save</button>
<button class="sec" id="again">Learn again</button></div>
<p id="saved"></p></section>

</main>
<div id="toast"></div>
<script>
const $=s=>document.querySelector(s),N=5;
async function api(p,o={}){const r=await fetch(p,o);const j=await r.json().catch(()=>({}));
 if(!r.ok)throw new Error(j.error||r.statusText);return j}
function toast(m,err){const t=$('#toast');t.textContent=m;t.className=err?'show err':'show';
 clearTimeout(t._h);t._h=setTimeout(()=>t.className='',2500)}

let since=0,running=false,firstLabel='ON',groups=[],rows=[],result=null;
const other=l=>l==='ON'?'OFF':'ON';
const keyOf=f=>f.protocol+':'+(f.state||f.value||'');
const bytesOf=f=>f.state?f.state.match(/../g):[String(f.value||'')];
const group=l=>groups.find(g=>g.label===l);

// BLUESTARHEAVY: byte 10 = (byte1 + ... + byte9) & 0xFF. null = not applicable.
function cksum(f){if(f.protocol!=='BLUESTARHEAVY'||!f.state)return null;
 const b=f.state.match(/../g).map(h=>parseInt(h,16));let s=0;for(let i=1;i<=9;i++)s+=b[i];
 return(s&255)===b[10]}
function diffIdx(a,b){const x=bytesOf(a),y=bytesOf(b),d=[];
 for(let i=0;i<Math.max(x.length,y.length);i++)if(x[i]!==y[i])d.push(i);return d}
function codeEl(f,hl=[]){const c=document.createElement('code');
 bytesOf(f).forEach((h,i)=>{const s=document.createElement('span');s.textContent=h;
  if(hl.includes(i))s.className='hl';c.append(s,' ')});return c}

function addFrame(f){
 if(!running)return;
 let label,cls='',hl=[],ok=false;
 if(f.overflow||f.repeat||f.protocol==='UNKNOWN'){
  label=f.protocol==='UNKNOWN'?'not decoded':f.overflow?'incomplete':'repeat';cls='bad';
 }else{
  const k=keyOf(f);let g=groups.find(g=>g.key===k);
  if(!g&&groups.length<2){g={key:k,label:groups.length?other(groups[0].label):firstLabel,f,n:0};groups.push(g)}
  if(g){g.n++;label=g.label;cls=g.label==='ON'?'l-on':'l-off';ok=true}
  else{label='mismatch';cls='bad';let best=null;
   for(const gg of groups){const d=diffIdx(f,gg.f);if(!best||d.length<best.length)best=d}hl=best||[]}
 }
 rows.push({f,ok,label});
 const tr=document.createElement('tr');for(let i=0;i<4;i++)tr.append(document.createElement('td'));
 tr.cells[0].textContent=rows.length;
 tr.cells[1].textContent=label;tr.cells[1].className=cls;
 if(f.state||f.value)tr.cells[2].append(codeEl(f,hl));else tr.cells[2].textContent='—';
 const c=cksum(f);tr.cells[3].textContent=c===null?'n/a':c?'✓':'✗';if(c===false)tr.cells[3].className='bad';
 $('#rows').append(tr);
 update();
}

function update(){
 const on=group('ON')?.n||0,off=group('OFF')?.n||0;
 $('#con').textContent=on;$('#coff').textContent=off;
 const last=[...rows].reverse().find(r=>r.ok);
 const nextLabel=last?other(last.label):firstLabel;
 $('#next').textContent='Press On/Off now. The remote should switch to '+nextLabel+'.';
 if(on>=N&&off>=N)finish();
}

async function poll(){
 if(!running)return;
 try{const j=await api('/api/captures?since='+since);
  if(j.latest<since)since=j.latest; // device restarted
  for(const f of j.frames){since=Math.max(since,f.id);addFrame(f)}}catch(e){}
 if(running)setTimeout(poll,300);
}

async function start(){
 const pre=document.querySelector('input[name=pre]:checked').value;
 firstLabel=other(pre);groups=[];rows=[];result=null;
 $('#rows').replaceChildren();$('#summary').replaceChildren();$('#saved').textContent='';
 $('#save').hidden=true;$('#result').hidden=true;
 try{since=(await api('/api/captures')).latest}catch(e){toast('Device not reachable',1);return}
 $('#setup').hidden=true;$('#run').hidden=false;running=true;update();poll();
}

function line(state,text){const p=document.createElement('p');
 p.className=state===true?'ok':state===false?'bad':'mut';
 p.textContent=(state===true?'✓ ':state===false?'✗ ':'• ')+text;$('#summary').append(p)}
function codeLine(label,f,hl){const p=document.createElement('p');
 const b=document.createElement('b');b.textContent=label+': ';p.append(b,codeEl(f,hl));$('#summary').append(p)}

function finish(){
 running=false;$('#result').hidden=false;$('#summary').replaceChildren();
 $('#next').textContent='Learning finished.';
 const on=group('ON'),off=group('OFF'),bad=rows.filter(r=>!r.ok).length;
 if(!groups.length){line(false,'No presses received. Point the remote at the IR module and try again.');return}
 if(groups.length===1){const g=groups[0];
  if(g.n>=N){line(null,'All '+g.n+' presses sent the same code, so this remote uses a toggle: '+
   'one code switches the AC on and off. The ESP32 cannot tell which state the AC is in.');
   codeLine('Toggle',g.f,[]);result={toggle:g.f};$('#save').textContent='Save as ac_power';$('#save').hidden=false}
  else line(false,'Only '+g.n+' identical press(es) received. Need '+N+'.');
  return}
 line(on.n>=N,'ON: '+on.n+' identical presses'+(on.n<N?' (need '+N+')':''));
 line(off.n>=N,'OFF: '+off.n+' identical presses'+(off.n<N?' (need '+N+')':''));
 line(bad?null:true,bad?bad+' press(es) matched neither code (shown in the list). Usually a bad read; ignored.':
  'Every press matched the ON or the OFF code');
 const c1=cksum(on.f),c2=cksum(off.f);
 if(c1!==null)line(c1&&c2,c1&&c2?'Checksum valid on both codes':'Checksum INVALID: the capture is corrupt');
 const d=diffIdx(on.f,off.f);
 line(null,'ON and OFF differ in byte'+(d.length>1?'s ':' ')+d.join(', ')+' (highlighted)');
 codeLine('ON ',on.f,d);codeLine('OFF',off.f,d);
 if(on.n>=N&&off.n>=N&&c1!==false&&c2!==false){
  result={on:on.f,off:off.f};$('#save').textContent='Save as ac_on / ac_off';$('#save').hidden=false;
 }else line(false,'Not enough matching presses to save. Tap "Learn again".');
}

async function save(){
 const items=result.toggle?[['ac_power',result.toggle]]:[['ac_on',result.on],['ac_off',result.off]];
 try{const have=new Set((await api('/api/codes')).codes.map(c=>c.name));
  const clash=items.map(i=>i[0]).filter(n=>have.has(n));
  if(clash.length&&!confirm('Replace the existing '+clash.join(' and ')+'?'))return;
  for(const[n,f]of items){const body={name:n,protocol:f.protocol,bits:f.bits};
   if(f.state)body.state=f.state;else body.value=f.value;
   await api('/api/codes',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)})}
  $('#save').hidden=true;const s=$('#saved');s.className='ok';
  s.replaceChildren('✓ Saved '+items.map(i=>i[0]).join(' and ')+'. ');
  const a=document.createElement('a');a.href='/';a.className='nav';a.textContent='Go to the ON/OFF buttons →';s.append(a);
 }catch(e){toast(e.message,1)}
}

function reset(){running=false;$('#run').hidden=true;$('#result').hidden=true;$('#setup').hidden=false}
$('#start').onclick=start;
$('#finish').onclick=finish;
$('#restart').onclick=reset;
$('#again').onclick=reset;
$('#save').onclick=save;
</script></body></html>)HTML";
