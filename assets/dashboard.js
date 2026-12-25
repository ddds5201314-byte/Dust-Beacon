'use strict';
const $ = id => document.getElementById(id);

const finite = Number.isFinite;
const clamp = (v,lo,hi) => Math.max(lo,Math.min(v,hi));
const SECOND=1000, WINDOW=60*SECOND, STALE=5000, MAX_BREAK=4500;
const tint = {red:'#ff7056', yellow:'#ffbd3d', green:'#39dbb8', off:'#a9b2b7'};
const names = {red:'Red',yellow:'Amber',green:'Green',off:'Off'};
const series = [
 ['pm10','ten','PM10','µg/m³',0],
 ['pm25','fine','PM2.5','µg/m³',0],
 ['temp_c','temp','Temperature','°C',1],
 ['rh_pct','humid','Humidity','%',1]
];
const timeFmt = new Intl.DateTimeFormat('en-GB',{timeZone:'Asia/Shanghai',hour:'2-digit',minute:'2-digit',second:'2-digit',hourCycle:'h23'});
function hhmmss(t){return timeFmt.format(t)}
const valueText = (v,n) => finite(v)? v.toFixed(n) : '—';

// The S3 serial packet contains readings, not an LED acknowledgement.
// This is an indicator derived from DustLamps.h, including the 5 µg/m³ return bands.
function bandFor(pm,previous='off'){
 if(!finite(pm)||pm<0||pm>=65535)return 'off';
 if(pm>=100 || (previous==='red'&&pm>=95))return 'red';
 if(pm>=50 || ((previous==='yellow'||previous==='red')&&pm>=45))return 'yellow';
 return 'green';
}
function asPoint(d,t,previous){
 const sample = {t,seq:d.seq,mark:0};
 for(const [key] of series){
  let v=d[key];
  if(!finite(v)||(key.startsWith('pm')&&(v<0||v>=65535))||(key==='rh_pct'&&(v<0||v>100))||(key==='temp_c'&&(v< -50||v>150)))v=null;
  sample[key]=finite(v)&&(key==='temp_c'||key==='rh_pct')?Number(v.toFixed(1)):v;
 }
 const sameRun=previous&&t>=previous.t&&t-previous.t<STALE;
 sample.band=bandFor(sample.pm10,sameRun?previous.band:'off');
 return sample;
}

// The sample array is loaded locally from recording.js.
function csvText(rows){
 const heading='sample_time_utc,sequence,PM10_ug_m3,PM2.5_ug_m3,temperature_C,humidity_pct,marked_at_utc';
 const lines=rows.map(p=>[new Date(p.t).toISOString(),p.seq,p.pm10,p.pm25,p.temp_c,p.rh_pct,p.mark?new Date(p.mark).toISOString():''].join(','));
 return '\ufeff'+[heading,...lines].join('\r\n');
}
$('export').onclick=()=>{
 if(!historyRows.length)return;
 const a=document.createElement('a');
 const url=URL.createObjectURL(new Blob([csvText(historyRows)],{type:'text/csv;charset=utf-8'}));
 a.href=url;a.download='Dust-Beacon-Bench-'+new Date().toISOString().slice(0,19).replace(/[-:]/g,'')+'Z.csv';
 document.body.append(a);a.click();a.remove();
 setTimeout(()=>URL.revokeObjectURL(url),5000);
};

// All traces are rendered from timestamped sensor packets. A missing reading breaks the line.
const ns='http://www.w3.org/2000/svg';
function shape(parent,tag,attrs={},text){
 const el=document.createElementNS(ns,tag);
 for(const [attr,v] of Object.entries(attrs))el.setAttribute(attr,v);
 if(text!==undefined)el.textContent=text;
 parent.appendChild(el);return el;
}
const round=n=>Math.round(n*10)/10;
function runs(data,key){
 const output=[];let run=[];
 for(const p of data){
  const valid=finite(p[key]);
  if(!valid || (run.length && p.t-run.at(-1).t>MAX_BREAK)){
   if(run.length)output.push(run);run=[];
  }
  if(valid)run.push(p);
 }
 if(run.length)output.push(run);
 return output;
}
// Horizontal tangents keep the small curves inside their two measured endpoints.
function trace(coords,soft){
 let path='M'+round(coords[0].x)+' '+round(coords[0].y);
 for(let i=1;i<coords.length;i++){
  const a=coords[i-1],b=coords[i];
  const h=round((a.x+b.x)/2);
  path+=soft?' C'+h+' '+round(a.y)+' '+h+' '+round(b.y)+' '+round(b.x)+' '+round(b.y):' L'+round(b.x)+' '+round(b.y);
 }
 return path;
}
function scaleFor(min,max,h,font){
 const n=clamp(Math.floor(h/(font*1.28)),3,8);
 const unit=(Math.max(10,(max-min)*1.24))/n;
 const exponent=Math.pow(10,Math.floor(Math.log10(unit)));
 const step=Math.max(1,([1,2,2.5,5,10].find(v=>v*exponent>=unit)||10)*exponent);
 const bottom=Math.max(0,Math.round(((min+max)-n*step)/(2*step))*step);
 const top=Math.max(bottom+n*step,Math.ceil(max/step)*step);
 return {bottom,top,step};
}
function spark(key,name,unit,dec,end){
 const root=$(key+'Plot'),w=root.clientWidth,h=root.clientHeight;
 if(w<=1||h<=1)return;
 root.setAttribute('viewBox','0 0 '+w+' '+h);
 const host=document.createDocumentFragment(),seriesRuns=runs(samples,key),vals=seriesRuns.flat().map(s=>s[key]);
 if(!vals.length){
  shape(host,'path',{d:'M0 '+h*.5+' H'+w,stroke:'#5b6365','stroke-dasharray':'3 5'});
  root.setAttribute('aria-label',name+' No data');root.replaceChildren(host);return;
 }
 const lo=Math.min(...vals),hi=Math.max(...vals),spread=Math.max(hi-lo,key==='pm25'?4:key==='rh_pct'?1:.6);
 const x=p=>2+(w-4)*(1-(end-p.t)/WINDOW);
 const y=p=>h*.47-h*.65*(p[key]-(hi+lo)/2)/spread;
 const defs=shape(host,'defs'),id='fade-'+key,grad=shape(defs,'linearGradient',{id,x1:0,x2:0,y1:0,y2:1});
 shape(grad,'stop',{offset:'0%','stop-color':tint.green,'stop-opacity':.23});
 shape(grad,'stop',{offset:'100%','stop-color':tint.green,'stop-opacity':0});
 for(const r of seriesRuns){
  const pts=r.map(p=>({x:x(p),y:y(p)})),path=trace(pts,true);
  if(r.length>1){
   shape(host,'path',{fill:'url(#'+id+')',d:path+' L'+round(pts.at(-1).x)+' '+h+' L'+round(pts[0].x)+' '+h+' Z'});
   shape(host,'path',{fill:'none',stroke:tint.green,'stroke-width':clamp(w/91,1.4,3),'stroke-linejoin':'round','stroke-linecap':'round',d:path});
  }
  if(r.length===1||r===seriesRuns.at(-1))shape(host,'circle',{cx:pts.at(-1).x,cy:pts.at(-1).y,r:clamp(w/86,1.8,3),fill:tint.green});
 }
 root.setAttribute('aria-label',name+'  over 60 s, low '+valueText(lo,dec)+', high '+valueText(hi,dec)+' '+unit);
 root.replaceChildren(host);
}
let scene=null,selectedT=null,hoverX=null,pinned=false,lastChartSignature='';
function hideTip(){
 selectedT=null;hoverX=null;pinned=false;$('tooltip').hidden=true;$('guide').hidden=true;
}
function inspectPoint(){
 if(!scene?.points.length|| (hoverX===null&&selectedT===null))return;
 const {points,x,y,w,h,base}=scene;
 let p;
 if(hoverX!==null&&!pinned){
  p=points.reduce((a,b)=>Math.abs(x(a)-hoverX)<=Math.abs(x(b)-hoverX)?a:b);
  if(Math.abs(x(p)-hoverX)>Math.max(22,w*.046)){hideTip();return}
 }else p=points.find(a=>a.t===selectedT);
 if(!p){hideTip();return}
 selectedT=p.t;
 const tip=$('tooltip'),guide=$('guide');
 const posX=x(p),posY=y(p.pm10);
 guide.style.left=round(posX)+'px';guide.style.bottom=(h-base)+'px';
 guide.style.setProperty('--y',round(posY-10.5)+'px');guide.hidden=false;
 tip.textContent=hhmmss(p.t)+(p.mark?'  ·  Marked':'')+'\nPM10  '+p.pm10+' µg/m³     PM2.5  '+valueText(p.pm25,0)+' µg/m³\nTemp.  '+valueText(p.temp_c,1)+' °C     RH  '+valueText(p.rh_pct,1)+' %';
 tip.hidden=false;
 tip.style.left=clamp(posX+tip.offsetWidth+18>w?posX-tip.offsetWidth-14:posX+14,0,Math.max(0,w-tip.offsetWidth))+'px';
 tip.style.top=clamp(posY-tip.offsetHeight*.5,1,Math.max(1,base-tip.offsetHeight))+'px';
}
function timeline(end){
 const svg=$('plot'),w=svg.clientWidth,h=svg.clientHeight;
 if(w<2||h<2)return;
 const font=clamp(Math.min(w*.011,h*.096),11,25),small=w<570;
 const lg=clamp(font*1.34,14,32),top=font*.64,base=h-font*2.5;
 const paths=runs(samples,'pm10'),points=paths.flat(),values=points.map(p=>p.pm10);
 const lo=points.length?Math.min(...values):0,hi=points.length?Math.max(...values):100;
 const domain=scaleFor(lo,hi,base-top,font);
 const left=font*(String(domain.top).length*.6+.87),right=w-font*(Math.max(2,String(values.at(-1)??'').length)*.76+.85);
 const x=p=>left+(right-left)*(1-(end-p.t)/WINDOW), y=v=>base-(base-top)*(v-domain.bottom)/(domain.top-domain.bottom);
 svg.setAttribute('viewBox','0 0 '+w+' '+h);
 svg.setAttribute('aria-label',points.length?'PM10 over 60 s, low '+lo+', peak '+hi+' µg/m³, '+points.length+(points.length===1?' sample':' samples'):'PM10 waiting for samples');
 const host=document.createDocumentFragment();
 const defs=shape(host,'defs'),grid=shape(host,'g',{'font-size':font,fill:'#dcdedb'});
 const gridLines=shape(grid,'g',{stroke:'#60696c','stroke-opacity':.76,'stroke-width':.85,'stroke-dasharray':'2 4'});
 const axisText=(xx,yy,s,a='middle',extra={})=>shape(grid,'text',{x:xx,y:yy,'text-anchor':a,...extra},s);
 for(let v=domain.bottom;v<=domain.top+.0001;v+=domain.step){
  const yy=round(y(v));
  if(v!==domain.bottom)shape(gridLines,'path',{d:'M'+round(left-5)+' '+yy+' H'+w});
  axisText(left-font*.98,yy+font*.345,String(round(v)),'end');
 }
 shape(grid,'path',{stroke:'#8a9293','stroke-width':1,d:'M'+left+' '+base+' H'+right});
 for(const s of [60,45,30,15,0]){
  const xx=round(x({t:end-s*1000}));
  shape(gridLines,'path',{d:'M'+xx+' '+round(top)+' V'+base,'stroke-opacity':.52});
  shape(grid,'path',{d:'M'+xx+' '+base+' v'+font*.42,stroke:'#99a2a4'});
  axisText(xx,base+font*1.78,s?'−'+s+' s':'Now');
 }
 $('plotEmpty').hidden=!!points.length;
 $('plotEmpty').textContent=online?'Waiting for readings':'Waiting for beacon';
 if(points.length){
  const gradient=shape(defs,'linearGradient',{id:'spectrum',gradientUnits:'userSpaceOnUse',x1:left,x2:right,y1:0,y2:0});
  const offset=(p)=>clamp((x(p)-left)/(right-left),0,1);
  let prev=null;
  for(const p of points){
   if(prev&&p.band!==prev.band){
    const rise=p.pm10>prev.pm10,edge=rise?(p.band==='red'?100:50):(prev.band==='red'?95:45);
    const k=clamp((edge-prev.pm10)/(p.pm10-prev.pm10||1),.03,.97);
    const f=offset(prev)*(1-k)+offset(p)*k;
    shape(gradient,'stop',{offset:Math.max(offset(prev),f-.006),'stop-color':tint[prev.band]});
    shape(gradient,'stop',{offset:Math.min(offset(p),f+.006),'stop-color':tint[p.band]});
   }
   shape(gradient,'stop',{offset:offset(p),'stop-color':tint[p.band]});
   prev=p;
  }
  const stripes=shape(defs,'pattern',{id:'lines',patternUnits:'userSpaceOnUse',width:clamp(w/140,6,17),height:h});
  shape(stripes,'path',{d:'M.5 0 V'+h,stroke:'white','stroke-width':1});
  const mask=shape(defs,'mask',{id:'texture',maskUnits:'userSpaceOnUse',x:0,y:0,width:w,height:h});
  shape(mask,'rect',{width:w,height:h,fill:'url(#lines)'});
  const marks=shape(host,'g');
  for(const r of paths){
   const pts=r.map(p=>({x:x(p),y:y(p.pm10)})),path=trace(pts,false);
   if(pts.length>1){
    const area=path+' L'+round(pts.at(-1).x)+' '+base+' L'+round(pts[0].x)+' '+base+' Z';
    shape(host,'path',{d:area,fill:'url(#spectrum)',opacity:.045});
    shape(host,'path',{d:area,fill:'url(#spectrum)',mask:'url(#texture)',opacity:.275});
    shape(host,'path',{d:path,fill:'none',stroke:'url(#spectrum)','stroke-width':clamp(w/500,2.1,4.1),'stroke-linejoin':'round','stroke-linecap':'round','data-line':'pm10'});
   }else shape(host,'circle',{cx:x(r[0]),cy:y(r[0].pm10),r:3,fill:tint[r[0].band]});
  }
  for(const p of points.filter(a=>a.mark)){
   const xx=round(x(p));
   shape(marks,'path',{d:'M'+xx+' '+round(y(p.pm10))+' V'+base,stroke:'#eaece7','stroke-dasharray':'4 3',opacity:.8});
   shape(marks,'path',{d:'M'+(xx-5)+' '+(base-15)+'h10v15l-5 -3 -5 3Z',fill:'#fff7eb',stroke:'#151819','stroke-width':1.4,'data-mark':'true'});
  }
  const first=points[0],last=points.at(-1),peak=points.find(p=>p.pm10===hi);
  const label=(p,xx,yy,sz,align='start')=>shape(host,'text',{x:xx,y:yy,'text-anchor':align,'font-size':sz,fill:tint[p.band],'font-weight':690,'paint-order':'stroke',stroke:'#15191b','stroke-width':3,'stroke-linejoin':'round'},p.pm10);
  const dot=p=>shape(host,'circle',{cx:round(x(p)),cy:round(y(p.pm10)),r:clamp(font*.39,4.1,8),fill:tint[p.band],stroke:'#15191b','stroke-width':1.4});
  const separation=x(last)-x(first);
  if(separation>font*5)dot(first);
  if(separation>font*9&&(x(peak)-x(first)>font*5||hi===lo)&&!small)
   label(first,x(first)+font*.65,y(first.pm10)-font*.46,font*1.1);
  if(points.length>1&&hi>lo){
   const xx=x(peak),yy=y(hi),tone=tint[peak.band],size=font*1.02;
   const tag='Peak '+hi,tw=size*(3.6+String(hi).length*.61),th=size*1.75;
   const alignLeft=(right-xx<tw+5.5*font);
   const bx=clamp(alignLeft?xx-tw-12:xx+11,0,w-tw-2);
   const by=Math.max(-font*.95,yy-th-font*1.1);
   const tailX=alignLeft?bx+tw-5:bx+5;
   const tagGroup=shape(host,'g',{'class':'peak-note'});shape(tagGroup,'line',{x1:xx,y1:yy,x2:tailX,y2:by+th*.72,stroke:tone,'stroke-width':1.25});
   shape(tagGroup,'rect',{x:bx,y:by,width:tw,height:th,rx:3,stroke:tone,fill:'#161a1c','stroke-width':1});
   shape(tagGroup,'text',{x:bx+tw/2,y:by+th*.5+size*.33,'text-anchor':'middle','font-weight':590,fill:tone,'font-size':size},tag);
   dot(peak);
  }
  dot(last);
  if(liveNow(Date.now())&&finite(current?.pm10)){
   const labelY=clamp(y(last.pm10)-font*.56,lg,base-font*.42);
   label(last,Math.min(w-1,x(last)+font*.69+String(last.pm10).length*lg*.55),labelY,lg,'end');
  }
 }
 scene={points,x,y,w,h,base};svg.replaceChildren(host);inspectPoint();
}
function draw(now=Date.now(),force=false){
 const end=liveNow(now)?current.t:now;
 samples=samples.filter(p=>p.t>=end-WINDOW&&p.t<=end+50);
 const signature=[current?.seq,liveNow(now)?end:Math.floor(end/1000),samples.length,samples.filter(s=>s.mark).map(s=>s.t).join(','),online].join('/');
 if(!force&&signature===lastChartSignature)return;
 lastChartSignature=signature;
 for(const [key,,name,unit,dec] of series.slice(1))spark(key,name,unit,dec,end);
 timeline(end);
}
function render(){panel();draw(current.t,true)}
const surface=$('timeline');
surface.addEventListener('pointermove',event=>{
 if(!pinned&&event.pointerType!=='touch'){hoverX=event.clientX-surface.getBoundingClientRect().left;inspectPoint()}
});
surface.addEventListener('pointerleave',()=>{if(!pinned)hideTip()});
surface.addEventListener('click',event=>{
 const prior=pinned?selectedT:null;
 pinned=false;hoverX=event.clientX-surface.getBoundingClientRect().left;inspectPoint();
 if(selectedT===prior){hideTip();return}
 pinned=selectedT!==null;
});
surface.addEventListener('keydown',event=>{
 if(!scene?.points.length)return;
 if(event.key==='Escape'){hideTip();return}
 if(event.key==='Enter'&&selectedT!==null){bookmark(scene.points.find(p=>p.t===selectedT));event.preventDefault();return}
 if(!['ArrowLeft','ArrowRight','Home','End'].includes(event.key))return;
 event.preventDefault();
 const a=scene.points,at=a.findIndex(p=>p.t===selectedT);
 let i=at===-1?a.length-1:clamp(at+(event.key==='ArrowLeft'?-1:1),0,a.length-1);
 if(event.key==='Home')i=0;
 if(event.key==='End')i=a.length-1;
 pinned=true;hoverX=null;selectedT=a[i].t;inspectPoint();
});
surface.addEventListener('blur',hideTip);

function fullscreenState(){
 const el=$('camera'),full=!!(document.fullscreenElement||document.webkitFullscreenElement||el.classList.contains('expanded'));
 $('full').title=full?'Exit full screen':'Full screen';
 $('full').setAttribute('aria-label',$('full').title);
 $('full').querySelector('use').setAttribute('href',full?'#i-exit':'#i-full');
}
function expandedFallback(){
 $('camera').classList.toggle('expanded');fullscreenState();
}
$('full').onclick=async()=>{
 const el=$('camera');
 if(el.classList.contains('expanded')){expandedFallback();return}
 try{
  if(document.fullscreenElement)await document.exitFullscreen();
  else if(document.webkitFullscreenElement)document.webkitExitFullscreen();
  else if(el.requestFullscreen)await el.requestFullscreen();
  else if(el.webkitRequestFullscreen)el.webkitRequestFullscreen();
  else expandedFallback();
 }catch{if(!document.fullscreenElement&&!document.webkitFullscreenElement)expandedFallback()}
 fullscreenState();
};
document.addEventListener('fullscreenchange',fullscreenState);
document.addEventListener('webkitfullscreenchange',fullscreenState);
document.addEventListener('keydown',e=>{
 if(e.key==='Escape'&&$('camera').classList.contains('expanded'))expandedFallback();
});

const online=true, historyRows=[];
for (const row of recording) historyRows.push(asPoint(row, row.t, historyRows.at(-1)));
const initialIndex = Math.min(30,historyRows.length-1);
let current, samples=[], slot=initialIndex, replay=0, cycle=0, endCycle=0, toastTimer=0;
function liveNow(){return !!current}
function inform(text,ms=2100,active=false){
 clearTimeout(toastTimer);$('toast').textContent=text;$('toast').classList.toggle('spray',active);$('toast').hidden=false;
 toastTimer=setTimeout(()=>{$('toast').hidden=true},ms);
}
function bookmark(p){if(!p)return;p.mark=p.mark?0:Date.now();inform((p.mark?'Bookmarked · ':'Bookmark removed · ')+hhmmss(p.t));render()}
function panel(){
 const p=current;
 document.body.dataset.band=p.band;
 $('clock').textContent=hhmmss(p.t);
 for(const [key,id,,u,d] of series){const n=$(id);n.textContent=valueText(p[key],d);if(id==='ten')n.dataset.size=String(n.textContent.length);}
 $('bandLabel').textContent=names[p.band];
 $('message').textContent=p.band==='yellow'?'Check respirator':p.band==='red'?'High dust':p.band==='off'?'Data unavailable':'Monitor dust';
 $('mark').classList.toggle('is-marked',!!p.mark);$('markLabel').textContent=p.mark?'Bookmarked':'Bookmark';
 $('mark').setAttribute('aria-pressed',String(!!p.mark));
 $('mark').title=p.mark?'Remove bookmark':'Bookmark this reading';
}
function go(n){slot=n;current=historyRows[n];samples=historyRows.slice(0,n+1).filter(p=>p.t>=current.t-WINDOW);hideTip();render()}
function stopReplay(){
 clearTimeout(replay);replay=0;$('playback').setAttribute('aria-pressed','false');
 $('playback').querySelector('use').setAttribute('href','#i-play');$('playback').querySelector('span').textContent='Play';
}
function step(){
 if(slot>=historyRows.length-1){stopReplay();return}
 replay=setTimeout(()=>{go(slot+1);step()},historyRows[slot+1].t-current.t);
}
$('playback').onclick=()=>{
 if(replay){stopReplay();return}
 if(slot>=historyRows.length-1)go(0);
 $('playback').setAttribute('aria-pressed','true');$('playback').querySelector('use').setAttribute('href','#i-pause');$('playback').querySelector('span').textContent='Pause';
 step();
};
$('mark').onclick=()=>bookmark(current);
function finishCycle(text){
 clearInterval(cycle);cycle=0;endCycle=0;
 const el=$('spray');el.setAttribute('aria-pressed','false');el.setAttribute('aria-label','Spray Now');
 el.querySelector('use').setAttribute('href','#i-spray');el.querySelector('span').textContent='Spray Now';
 el.title='Simulate one spray cycle. No hardware connected.';
 if(text)inform(text);
}
function updateCycle(){
 const left=endCycle-performance.now();
 if(left<=0){finishCycle('Spray demo complete');return}
 $('spray').style.setProperty('--left',(100*left/5000).toFixed(1)+'%');
 $('spray').querySelector('span').textContent='Stop · '+Math.ceil(left/1000)+' s';
}
$('spray').onclick=()=>{
 if(cycle){finishCycle('Spray demo stopped');return}
 const el=$('spray');el.setAttribute('aria-pressed','true');el.setAttribute('aria-label','Stop spray demo');el.querySelector('use').setAttribute('href','#i-stop');
 el.title='Stop the simulated spray cycle';endCycle=performance.now()+5000;cycle=setInterval(updateCycle,80);updateCycle();
 inform('Spray demo · No hardware connected',5000,true);
};
function openDialog(name){stopReplay();if(cycle)finishCycle('Spray demo stopped');$(name).showModal()}
$('status').onclick=$('help').onclick=()=>openDialog('settings');
// Previewing a band never changes the recorded samples, graph or export.
function selectBand(hue) {
 const preview=document.querySelector('.lamp-preview');
 preview.dataset.hue=hue;
 const pos={green:'Bottom',yellow:'Middle',red:'Top'};
 $('lamp-position').textContent=names[hue]+' · '+pos[hue];
 for (const button of document.querySelectorAll('[data-preview]')) {
  button.setAttribute('aria-pressed',String(button.dataset.preview===hue));
 }
}
for (const button of document.querySelectorAll('[data-preview]')) {
 button.onclick=()=>selectBand(button.dataset.preview);
}
$('signal').onclick=()=>{selectBand(current.band);openDialog('aboutLamp')};
$('toggle').onclick=()=>openDialog('caminfo');
$('rewind').onclick=()=>{go(0);$('settings').close()};
$('reset').onclick=()=>{go(initialIndex);$('settings').close()};
document.querySelectorAll('.dismiss').forEach(b=>b.onclick=()=>b.closest('dialog').close());
document.querySelectorAll('dialog').forEach(d=>d.onclick=e=>{if(e.target!==d)return;const r=d.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)d.close()});
document.addEventListener('visibilitychange',()=>{if(document.hidden){stopReplay();if(cycle)finishCycle('Spray demo stopped')}});
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&cycle)finishCycle('Spray demo stopped')});
surface.addEventListener('pointerdown',stopReplay);
surface.addEventListener('keydown',stopReplay);
go(initialIndex);
const observer=new ResizeObserver(()=>draw(current.t,true));
for(const el of [surface,...document.querySelectorAll('.metric')])observer.observe(el);
