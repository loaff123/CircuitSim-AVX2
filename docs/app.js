'use strict';
const $ = s => document.querySelector(s);
const all = s => [...document.querySelectorAll(s)];
const lang = new URLSearchParams(location.search).get('lang');
let zh = lang ? lang === 'zh' : location.protocol === 'file:';
const tr = (cn,en) => zh ? cn : en;
const hex = x => x.toString(16).padStart(16,'0');
const u64 = x => BigInt.asUintN(64,x);
function mix(x) {
  let z = u64(x + 0x9e3779b97f4a7c15n);
  z = u64((z ^ (z >> 30n))*0xbf58476d1ce4e5b9n);
  z = u64((z ^ (z >> 27n))*0x94d049bb133111ebn);
  return z ^ (z >> 31n);
}
// Same feedback network as tests/feedback.txt. The current state is sampled
// before either D input is committed. No benchmark runs in the browser.
function simulate() {
  let A=0, B=0, H=0n;
  const frames=[];
  for(let t=0;t<16;t++){
    const word=mix(mix(215n)+BigInt(t)*0x9e3779b97f4a7c15n);
    const x=Number(word&1n), s=Number((word>>1n)&1n);
    const p=A^x, q=s?p:B;
    [A,B,p,q].forEach((v,j)=>{if(v)H^=mix(BigInt(t*4+j));});
    frames.push({x,s,A,B,p,q,nextA:q,nextB:A,r:hex(word),H:hex(H)});
    [A,B]=[q,A];
  }
  return frames;
}
const frames=simulate(), keys=['x','s','A','B','p','q'];
let at=0, timer=null, group=0;
const on='#c5fa54', off='#768f9a';
const layout=[
  ['x',60,83],['A',60,165],['B',60,224],['p',346,119],['s',354,35],
  ['q',575,171],['nextA',674,171],['nextB',674,296]
];
const nameOf = k => k.startsWith('next')?'D'+k.at(-1):k;
function draw(){
  const f=frames[at];
  $('#nodes').innerHTML=layout.map(([k,x,y])=>
    `<g class="node ${f[k]?'on':''}" data-key="${k}" transform="translate(${x} ${y})">
    <rect x="-46" y="-22" width="92" height="44" rx="8"/>
    <text class="name" x="-17" y="7">${nameOf(k)}</text>
    <text class="value" x="21" y="8">${f[k]}</text></g>`).join('');
  for(const el of all('[data-line]'))el.setAttribute('stroke',f[el.dataset.line]?on:off);
  $('[data-dot]').setAttribute('fill',f.A?on:off);
  $('#route').setAttribute('d',f.s?'M477 119H503V146':'M477 224H503V198');
  $('#route').setAttribute('stroke',on);
  $('#tick').textContent='t = '+String(at).padStart(2,'0')+' / 15';
  $('#random').textContent='r = '+f.r;
  $('#digest').textContent='0x'+f.H;
  const groups=[[tr('输入','Inputs'),'x','s'],[tr('当前状态','Current state'),'A','B'],
    [tr('组合输出','Logic outputs'),'p','q'],[tr('下一状态','Next state'),'nextA','nextB']];
  $('#signals').innerHTML=groups.map(([label,...pair])=>
    `<div class="signal">${label}<span class="bits">${pair.map(k=>
    `<span class="bit ${f[k]?'on':''}">${nameOf(k)} <b>${f[k]}</b></span>`).join('')}</span></div>`).join('');
  $('#explain').textContent=tr(
    `s = ${f.s}，MUX 选择 ${f.s?'p':'B'}。采样 [A, B, p, q] = ${f.A}${f.B}${f.p}${f.q}，随后 [A, B] 从 ${f.A}${f.B} 同步变为 ${f.nextA}${f.nextB}。`,
    `s = ${f.s} selects ${f.s?'p':'B'}. Sample [A, B, p, q] = ${f.A}${f.B}${f.p}${f.q}, then clock [A, B] from ${f.A}${f.B} to ${f.nextA}${f.nextB}.`);
  all('#waves button').forEach((b,i)=>b.setAttribute('aria-current',String(i===at)));
  $('#prev').disabled=at===0;
  $('#next').disabled=at===15;
  $('#playText').textContent=timer?tr('暂停','Pause'):at===15?tr('重播','Replay'):tr('播放','Play');
  $('#symbol').textContent=timer?'Ⅱ':'▶';
}
function seek(t){
  clearInterval(timer); timer=null;at=Math.max(0,Math.min(15,t));draw();
}
$('#next').onclick=()=>seek(at+1);
$('#prev').onclick=()=>seek(at-1);
$('#reset').onclick=()=>seek(0);
$('#play').onclick=()=>{
  if(timer){seek(at);return;}
  if(at===15)at=0;
  timer=setInterval(()=>{if(at===14)seek(15);else {++at;draw();}},1050);
  draw();
};
document.addEventListener('keydown',e=>{
  if(e.altKey||e.metaKey||e.ctrlKey)return;
  if(e.key==='ArrowLeft'||e.key==='ArrowRight'){
    e.preventDefault();seek(at+(e.key==='ArrowLeft'?-1:1));
  }
});
$('.labels').innerHTML=['t',...keys].map(k=>'<span>'+k+'</span>').join('');
$('#waves').innerHTML=frames.map((frame,i)=>
  `<button type="button" aria-label="t = ${i}"><span class="waveTime">${i}</span>${keys.map(k=>
  `<span class="trace ${frame[k]?'high':''} ${i&&frame[k]!==frames[i-1][k]?'rise':''}"></span>`).join('')}</button>`).join('');
all('#waves button').forEach((b,i)=>b.onclick=()=>seek(i));

const median=xs=>[...xs].sort((a,b)=>a-b)[1];
const ms=x=>x.toFixed(3);
function table(){
  const labels=zh?['全部','深链','阵列乘法器','寄存器堆']:['All','Deep chain','Multiplier','Register file'];
  const specs=['64','12','600','16 × 16','8 × 8','32 × 32','128 × 32 · 16W','64 × 64 · 8W','256 × 16 · 24W'];
  $('#filters').innerHTML=labels.map((name,i)=>`<button aria-pressed="${i===group}" class="${i===group?'active':''}">${name}</button>`).join('');
  all('#filters button').forEach((btn,i)=>btn.onclick=()=>{group=i;table();$('#filters button.active').focus({preventScroll:true});});
  const top=Math.max(...measurements.rows.flatMap(r=>[median(r.reference),median(r.candidate)]));
  const pair=x=>`<div class="pair"><div class="rail"><div style="width:${100*x/top}%"></div></div><span>${ms(x)}</span></div>`;
  $('tbody').innerHTML=measurements.rows.map(r=>{
    const kind=Math.ceil(r.id/3);
    if(group && group!==kind)return '';
    const a=median(r.reference),b=median(r.candidate);
    const details=specs[r.id-1]+(kind===1?tr(' 门窗口',' gates'):kind===2?tr(' 位',' bits'):'');
    return `<tr data-case="${r.id}"><td>${String(r.id).padStart(2,'0')} · ${labels[kind]}<small>${details}</small></td>
    <td>${pair(a)}${pair(b)}</td><td>${r.reference.map(ms).join(' / ')}</td><td>${r.candidate.map(ms).join(' / ')}</td>
    <td>${(a/b).toFixed(3)}×</td><td>${r.pass?tr('一致','PASS'):tr('失败','FAIL')}</td></tr>`;
  }).join('');
}
function language(){
  document.documentElement.lang=zh?'zh-Hans':'en';
  document.title='CircuitSim · '+tr('数字电路仿真','Digital circuit simulator');
  for(const e of all('[data-zh]')){
    e.dataset.en??=e.textContent;
    e.textContent=tr(e.dataset.zh,e.dataset.en);
  }
  for(const [id,title] of [['reset',tr('复位','Reset')],['prev',tr('上一周期','Previous cycle')]]){
    $('#'+id).title=title;$('#'+id).setAttribute('aria-label',title);
  }
  $('#language').textContent=tr('EN','中文');
  draw();table();
}
$('#language').onclick=()=>{
  zh=!zh;language();
  if(location.protocol!=='file:'){
    const u=new URL(location.href);u.searchParams.set('lang',zh?'zh':'en');history.replaceState(null,'',u);
  }
};
language();
