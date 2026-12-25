#pragma once
static const char VIEWER[] PROGMEM=R"VIEW(
<!doctype html>
<html lang="zh-CN">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#121514">
<link rel="icon" href="data:,">
<title>粉尘信标 · 现场监测</title>
<style>
*{box-sizing:border-box}
:root{color-scheme:dark;--paper:#f3f0e6;--muted:#a5aca7;--line:#383e3b;--amber:#ffb267;--mint:#8edabd}
body{margin:0;background:#121514;color:var(--paper);font:15px system-ui,-apple-system,"PingFang SC","Microsoft YaHei",sans-serif;-webkit-font-smoothing:antialiased}
main{width:min(1320px,91vw);margin:auto;padding:clamp(20px,4vh,48px) 0 max(18px,env(safe-area-inset-bottom))}
header,.row,footer,.controls,.readings,.l,.mode,button{display:flex;align-items:center;justify-content:space-between}
.l{gap:12px}.mode,button{gap:8px}.word{font-size:20px;font-weight:650;letter-spacing:1px}.sub{letter-spacing:2px;font:11px ui-monospace,monospace;color:var(--muted);padding-left:14px;border-left:1px solid #545856}
header{padding-bottom:22px;border-bottom:1px solid var(--line)}
.muted,footer,.mode,.unit,.small{color:var(--muted)}
.mode,.small,.muted{font-size:13px}
#dot{height:8px;width:8px;background:var(--amber);border-radius:50%}#dot.ok{background:var(--mint)}
section{display:grid;grid-template-columns:1.38fr 1fr;gap:clamp(32px,4vw,70px);padding:32px 0}
.camera{position:relative;isolation:isolate;border-radius:3px;overflow:hidden;background:radial-gradient(ellipse at center,#262e2a 0%,#1c2220 62%,#181c1a);min-height:420px;aspect-ratio:4/3;max-height:74vh;max-width:100%;width:100%;align-self:center}
.camera:before{content:"";position:absolute;inset:26px;opacity:.7;--a:linear-gradient(#65716a,#65716a);background:var(--a) 0 0, var(--a) 0 0,var(--a) 100% 0,var(--a) 100% 0,var(--a) 0 100%,var(--a) 0 100%,var(--a) 100% 100%,var(--a) 100% 100%;background-size:19px 1px,1px 19px;background-repeat:no-repeat}
#frame{position:absolute;inset:0;width:100%;height:100%;object-fit:contain;background:#080a09}
#frame[hidden],#startArea[hidden]{display:none}
.controls,.lensTop{position:absolute;left:0;right:0;padding:28px 32px}
.lensTop{top:0;display:flex;align-items:center;justify-content:space-between;gap:8px;font-size:13px;padding:36px 40px}
#lensState{color:#ced4cf;font-size:12px}.controls{bottom:0;padding:36px 40px}
.playing .controls{background:linear-gradient(transparent,rgba(0,0,0,.84));padding:42px 26px 24px}
.playing .lensTop{background:linear-gradient(rgba(0,0,0,.72),transparent);padding:22px 26px 40px}
#startArea{position:absolute;inset:0;display:grid;place-content:center;justify-items:center;gap:12px}
#startArea p{margin:0;color:#bec6c1;font-size:13px}
#lens{width:68px;height:68px;color:#d0d7ce}
#lensMessage{font-size:20px;font-weight:500}
button{font:inherit;color:#191e1b;background:var(--paper);border:0;border-radius:30px;cursor:pointer;font-size:14px;font-weight:600;padding:13px 19px;min-height:44px;white-space:nowrap}
button:focus-visible{outline:3px solid var(--amber);outline-offset:4px}
button:before{content:"";border-left:9px solid #191e1b;border-top:6px solid transparent;border-bottom:6px solid transparent}
button[aria-pressed=true]:before{border:none;width:10px;height:10px;background:#191e1b}
#caption{font-size:12px;color:#c4c9c5}
aside{display:flex;flex-direction:column;justify-content:center;min-width:0;gap:clamp(17px,2.5vh,32px)}
h1{font-size:19px;font-weight:560;margin:0}.mainReading{display:flex;gap:15px;align-items:baseline;margin-top:13px}
#ten,.n{font-family:"Helvetica Neue",Arial,sans-serif;font-weight:450;font-variant-numeric:tabular-nums;line-height:1}
#ten{font-size:clamp(94px,10.3vw,162px);letter-spacing:-.06em;margin-left:-.045em;color:var(--amber)}
#ten.long{font-size:clamp(72px,8vw,114px)}
.unit{font-size:15px;white-space:nowrap}
.trend{padding-bottom:18px;border-bottom:1px solid var(--line)}
canvas{display:block;width:100%;height:clamp(80px,11vh,135px);margin:8px 0}
.n{font-size:clamp(24px,2.5vw,40px);display:inline-block;padding-top:10px;letter-spacing:-1px}
.readings{align-items:flex-start;gap:12px}.readings .unit{font-size:12px;margin-left:4px}.readings label{display:block;font-size:14px;color:#c6cbc7}
footer{border-top:1px solid var(--line);padding-top:17px;font-size:12px;gap:12px;flex-wrap:wrap}
@media(max-width:930px){section{grid-template-columns:1fr;gap:24px;padding:20px 0}main{width:min(92vw,630px)}.camera{min-height:0;aspect-ratio:16/9;max-height:none}.camera:before{inset:16px}.lensTop,.controls,.playing .controls,.playing .lensTop{padding:24px 26px}aside{gap:16px}#ten{font-size:96px}#ten.long{font-size:72px}canvas{height:86px}.n{font-size:30px}header{padding-bottom:17px}}
@media(max-width:540px){main{width:90vw;padding-top:max(18px,env(safe-area-inset-top))}.word{font-size:18px}.sub{display:none}.camera{aspect-ratio:1.5;min-height:213px}.camera.playing{aspect-ratio:4/3}.lensTop,.controls{padding:20px 22px}.playing .lensTop,.playing .controls{padding:14px 16px}.camera:before{inset:12px}.mode,.small,.muted,#caption,.lensTop{font-size:12px}#lens{width:44px;height:44px}#lensMessage{font-size:17px}#startArea{gap:8px;transform:translateY(-5px)}#startArea p{display:none}.mainReading{margin-top:9px}#ten{font-size:85px}.n{font-size:26px}.readings{gap:8px}.readings .unit{font-size:11px}.readings label,h1{font-size:14px}.trend{padding-bottom:12px}canvas{height:68px;margin:6px 0}button{font-size:13px;padding:11px 16px}footer{font-size:11px;gap:5px}section{gap:21px}aside{gap:14px}}
@media(max-width:360px){.n{font-size:22px}.readings .unit{display:block;margin:3px 0 0}.controls{padding:18px}.mainReading{gap:9px}#ten.long{font-size:60px}}
</style>
<main>
<header><div class="l"><svg width="29" height="28" viewBox="0 0 30 28" fill="none" stroke="#ffb267" stroke-width="3.8" stroke-linecap="round" aria-hidden="true"><path d="M3 22 10 8 M11 24 21 4 M21 22 27 10"/></svg><span class="word">粉尘信标</span><span class="sub">DUST BEACON</span></div><div class="mode" role="status"><span id="dot"></span><span id="connection">连接中</span></div></header>
<section>
<div class="camera" id="camera">
<img id="frame" alt="信标摄像头实时预览" hidden>
<div class="lensTop"><b>现场画面</b><span id="lensState">待机</span></div>
<div id="startArea">
<svg id="lens" viewBox="0 0 64 64" fill="none" stroke="currentColor" stroke-width="1.6" aria-hidden="true"><circle cx="32" cy="32" r="27"/><circle cx="32" cy="32" r="19" stroke-dasharray="1.7 3.275"/><path d="M26 21.6v20.8L44 32z" fill="currentColor" stroke="none"/></svg>
<div id="lensMessage" role="status">镜头已关闭</div>
<p>手动开启后实时预览</p></div>
<div class="controls"><span id="caption">本地传输 · 不录像</span><button id="toggle" type="button" aria-pressed="false">开启画面</button></div>
</div>
<aside>
<div><div class="row"><h1>PM10 颗粒物</h1><span class="small" id="age">等待读数</span></div>
<div class="mainReading"><span id="ten">—</span><span class="unit">µg/m³</span></div></div>
<div class="trend">
<div class="row small"><span>PM10 · 近 60 秒</span><span id="range">等待采样</span></div>
<canvas id="plot" height="96" role="img" aria-label="PM10 最近 60 秒趋势"></canvas>
<div class="row small"><span>60 秒前</span><span>现在</span></div>
</div>
<div class="readings">
<div><label>PM2.5</label><span id="fine" class="n">—</span><span class="unit">µg/m³</span></div>
<div><label>温度</label><span id="temp" class="n">—</span><span class="unit">°C</span></div>
<div><label>相对湿度</label><span id="humid" class="n">—</span><span class="unit">%</span></div>
</div>
</aside></section>
<footer><span id="packets">设备直连 · 约 2 秒一次采样</span><span>原型读数，仅供调试</span></footer>
</main>
<script>
'use strict';
const $=id=>document.getElementById(id);
let samples=[],lastSeq='',running=false,epoch=0,imageURL='',imageRequest=null,lastRead=0;
async function request(path,method,limit,ctl=new AbortController()){
 const timer=setTimeout(()=>ctl.abort(),limit);
 try{
  const res=await fetch(path,{method,headers:{'X-Beacon':'local'},cache:'no-store',signal:ctl.signal,credentials:'omit',referrerPolicy:'no-referrer'});
  if(!res.ok)throw Error(res.status);
  return method==='POST'?await res.blob():await res.json();
 }finally{clearTimeout(timer)}
}
function draw(){
 const c=$('plot'),g=c.getContext('2d'),w=c.clientWidth,h=c.clientHeight,r=Math.min(3,window.devicePixelRatio||1);
 c.width=w*r;c.height=h*r;g.scale(r,r);
 const t=Date.now();samples=samples.filter(p=>p.t>=t-60000&&p.t<=t+100);
 g.strokeStyle='#353c38';g.lineWidth=1;g.setLineDash([3,5]);
 for(let j=0;j<3;j++){const y=8+(h-16)*j/2;g.beginPath();g.moveTo(0,y);g.lineTo(w,y);g.stroke()}
 g.setLineDash([]);
 if(!samples.length){$('range').textContent='等待采样';return}
 const vals=samples.map(p=>p.y),lo=Math.min(...vals),hi=Math.max(...vals),top=Math.max(10,Math.ceil(hi*1.12/10)*10);
 $('range').textContent='峰值 '+hi+' µg/m³';
 const x=p=>(w-9)*(1-(t-p.t)/60000)+4,y=p=>h-8-(h-16)*p.y/top;
 g.lineWidth=2.2;g.lineCap='round';g.lineJoin='round';g.strokeStyle=g.fillStyle='#ffb267';
 samples.forEach((p,i)=>{
  const prev=samples[i-1];
  if(prev&&p.t-prev.t<4500){g.beginPath();g.moveTo(x(prev),y(prev));g.lineTo(x(p),y(p));g.stroke()}
  g.beginPath();g.arc(x(p),y(p),i===samples.length-1?3.5:1.25,0,2*Math.PI);g.fill();
 });
 c.setAttribute('aria-label','PM10 近 60 秒最低 '+lo+'，最高 '+hi+' 微克每立方米');
}
function show(d){
 const live=d&&d.link==='live'&&d.age_ms<=6000,missing=live&&[d.pm10,d.pm25,d.temp_c,d.rh_pct].some(v=>!Number.isFinite(v));
 $('dot').classList.toggle('ok',!!live&&!missing);
 $('connection').textContent=!d?'设备连接中断':d.link==='waiting'?'等待主板':!live?'主板数据中断':missing?'部分读数缺失':'设备在线';
 $('age').textContent=!d?'检查信标 Wi-Fi':!live?'暂无新读数':d.age_ms<1000?'刚刚更新':Math.floor(d.age_ms/1000)+' 秒前更新';
 for(const [id,key,n] of [['ten','pm10',0],['fine','pm25',0],['temp','temp_c',1],['humid','rh_pct',1]]){
  $(id).textContent=live&&Number.isFinite(d[key])?d[key].toFixed(n):'—';
 }
 $('ten').classList.toggle('long',$('ten').textContent.length>=4);
 if(live&&d.seq!==lastSeq){
   if(Number.isFinite(d.pm10))samples.push({t:Date.now()-d.age_ms,y:d.pm10});
   lastSeq=d.seq;
 }
 $('packets').textContent=d?'主板已传 '+d.rx+' 组 · 校验异常 '+d.errors+' 次':'请连接设备热点，页面将自动重试';
 draw();
}
async function read(){
 if(!document.hidden){
  try{const d=await request('/api/data','GET',3500);if(!['waiting','live','stale'].includes(d.link))throw Error();lastRead=Date.now();show(d)}
  catch(e){show(null)}
 }
 setTimeout(read,1000);
}
function dropImage(){
 $('frame').hidden=true;$('frame').removeAttribute('src');
 if(imageURL){URL.revokeObjectURL(imageURL);imageURL=''}
}
function stop(message='预览已关闭'){
 running=false;++epoch;if(imageRequest)imageRequest.abort();
 dropImage();$('camera').classList.remove('playing');$('startArea').hidden=false;
 $('lensMessage').textContent=message;$('lensState').textContent='待机';
 $('toggle').setAttribute('aria-pressed','false');$('toggle').textContent='开启画面';
}
async function updatePhoto(id){
 if(!running||epoch!==id||document.hidden)return;
 const ticket=new AbortController();imageRequest=ticket;
 let url='';
 try{
   const file=await request('/api/frame','POST',5500,ticket);
   if(file.type!=='image/jpeg'||!file.size)throw Error();
   url=URL.createObjectURL(file);
   const check=new Image();check.src=url;await check.decode();
   if(!running||id!==epoch||document.hidden){URL.revokeObjectURL(url);return}
   const previous=imageURL;imageURL=url;
   $('frame').src=url;$('frame').hidden=false;$('startArea').hidden=true;$('camera').classList.add('playing');
   $('lensState').textContent='实时预览';
   if(previous)URL.revokeObjectURL(previous);
   setTimeout(()=>updatePhoto(id),220);
 }catch(e){
   if(url)URL.revokeObjectURL(url);
   if(id===epoch)stop('无画面，请重试');
 }
}
$('toggle').onclick=()=>{
 if(running){stop();return}
 running=true;$('toggle').textContent='关闭画面';$('toggle').setAttribute('aria-pressed','true');
 $('lensState').textContent='连接中';$('lensMessage').textContent='正在获取画面…';updatePhoto(++epoch);
};
addEventListener('resize',draw);
addEventListener('pagehide',()=>stop());
document.addEventListener('visibilitychange',()=>{if(document.hidden)stop();else if(Date.now()-lastRead>6000)show(null)});
read();
</script></html>
)VIEW";
