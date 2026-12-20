import {analyze,render,tim,hex} from './core.mjs'
const $=id=>document.getElementById(id), dialog=document.querySelector('dialog')
const ctx=$('screen').getContext('2d'),keys=new Set()
const defaults=['Space','KeyE','KeyF','KeyQ','KeyA','KeyD','KeyW','KeyS','KeyZ','KeyC']
const names=['Cross','Circle','Square','Triangle','Left','Right','Up','Down','L1','R1']
const xbox=['A','B','X','Y','LB','RB','LT','RT','View','Menu','LS','RS','↑','↓','←','→','Home']
const padDefault=[0,1,2,3,14,15,12,13,4,5]
const library=[], imported=new Set(), db=await new Promise(resolve=>{
 const q=indexedDB.open('retroport',1)
 q.onupgradeneeded=()=>q.result.createObjectStore('games',{keyPath:'id'})
 q.onsuccess=()=>resolve(q.result)
 q.onerror=()=>resolve(null)
})
function rows(id,obj){
 $(id).replaceChildren()
 for(const [key,val] of Object.entries(obj)){
  const dt=document.createElement('dt'),dd=document.createElement('dd')
  dt.textContent=key;dd.textContent=val??'Unavailable';$(id).append(dt,dd)
 }
}
function download(blob,name){
 const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click()
 setTimeout(()=>URL.revokeObjectURL(a.href),5000)
}
let hardware={},selected,engine,report,profile,waiting,vm,paused,gamepad,dx=0,dy=0
const gl=document.createElement('canvas').getContext('webgl2')
const ext=gl?.getExtension('WEBGL_debug_renderer_info')
const info=fetch('/hardware').then(r=>r.json()).catch(()=>({}))
function showHardware(){
 rows('hardware',{CPU:hardware.cpu,Cores:(hardware.cores??'?')+' physical / '+hardware.threads+' logical',Memory:hardware.ram?hardware.ram+' GB':null,GPU:hardware.gpu||hardware.renderer,Display:hardware.display,Graphics:hardware.api})
 $('host').textContent='●  LOCAL   /   '+(hardware.os||'BROWSER').toUpperCase()
}
function save(){
 profile.fps=+$('fps').value;profile.scale=+$('scale').value
 try{localStorage.setItem(selected.id,JSON.stringify(profile))}catch{$('error').textContent='Profile storage is full.'}
}
function mapping(){
 $('mapping').replaceChildren()
 names.forEach((name,i)=>{
  const row=document.createElement('div'),key=document.createElement('button'),pad=document.createElement('select')
  row.className='row';row.textContent=name;key.textContent=waiting===i?'Press key…':profile.keys[i]
  key.onclick=()=>{waiting=i;mapping()}
  xbox.forEach((v,n)=>pad.add(new Option(v,n)))
  pad.value=profile.pad[i]
  pad.onchange=()=>{swap(profile.pad,i,+pad.value);save();mapping()}
  row.append(key,pad);$('mapping').append(row)
 })
}
function swap(arr,i,val){
 const j=arr.indexOf(val)
 if(j>=0)arr[j]=arr[i]
 arr[i]=val
}
$('reset').onclick=()=>{waiting=null;profile.keys=[...defaults];profile.pad=[...padDefault];save();mapping()}
$('scale').onchange=$('fps').onchange=save
for(const b of document.querySelectorAll('nav button'))b.onclick=()=>{
 waiting=null;mapping()
 for(const other of document.querySelectorAll('nav button')){
  $(other.dataset.page).hidden=b!==other;other.classList.toggle('on',b===other)
 }
}
function diagnostics(){
 const errors=report.issues
 $('status').textContent=errors.length?'●   BLOCKED':'●   FIRST FRAME VERIFIED'
 $('status').classList.toggle('bad',!!errors.length)
 $('launch').disabled=!!errors.length
 $('log').textContent=errors.length?errors.slice(0,10).join('\n')+'\nCheck the instruction list and bridge ports in README.md.':'Reachable code decoded. First frame completed. Later input paths can still encounter unsupported I/O.'
 $('detail').textContent=JSON.stringify(report,null,2)
}
function select(g){
 selected=g;waiting=null;engine=null
 $('remove').hidden=!imported.has(g.id)
 $('answer').textContent=$('error').textContent=''
 for(const [i,b] of Array.from($('library').children).entries())b.classList.toggle('on',library[i]===g)
 const start=performance.now()
 try{engine=analyze(g.bytes);report=engine.report}
 catch(e){report={issues:[e.message],dependencies:[]}}
 Object.assign(report,{name:g.name,sha256:g.id,fileBytes:g.bytes.length,analysisMs:performance.now()-start})
 $('title').textContent=g.name
 $('summary').textContent=report.issues[0]||g.help||'PS-X EXE  /  Custom homebrew'
 rows('analysis',{Format:report.format,Architecture:report.cpu,'Entry point':report.entry,'Payload':report.bytes?report.bytes+' bytes':null,'Decoded instructions':report.instructions,'Analysis time':report.analysisMs.toFixed(2)+' ms'})
 $('deps').innerText=report.dependencies.join('\n')||'No supported interface detected'
 const scale=Math.max(2,Math.min(4,Math.floor(innerHeight/300))),fps=hardware.threads<4?30:60
 $('rec').textContent='Suggested for this display and CPU · '+scale+'× at '+fps+' FPS. Canvas 2D, nearest-neighbor scaling.'
 profile=JSON.parse(localStorage.getItem(g.id)||'null')||{keys:[...defaults],pad:[...padDefault],scale,fps}
 $('scale').value=profile.scale;$('fps').value=profile.fps
 save();mapping();diagnostics()
}
async function add(g,persist=false,custom=persist){
 g.id=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',g.bytes)),x=>x.toString(16).padStart(2,'0')).join('')
 const found=library.find(x=>x.id===g.id)
 if(found)return found
 if(custom)imported.add(g.id)
 library.push(g)
 const b=document.createElement('button');b.textContent=g.name;b.onclick=()=>select(g);$('library').append(b)
 if(persist&&db){
  const q=db.transaction('games','readwrite').objectStore('games').put(g)
  q.onerror=()=>{$('error').textContent='Build loaded for this session only. Storage failed.'}
 }
 return g
}
$('import').onclick=()=>$('file').click()
$('remove').onclick=()=>{
 if(!imported.has(selected.id)||!confirm('Remove this library copy and its controls? Your original file stays on disk.'))return
 const i=library.indexOf(selected)
 db?.transaction('games','readwrite').objectStore('games').delete(selected.id)
 localStorage.removeItem(selected.id)
 imported.delete(selected.id)
 library.splice(i,1)
 $('library').children[i].remove()
 select(library[0])
}
$('file').onchange=async e=>{
 const f=e.target.files[0];if(!f)return
 e.target.value=''
 if(f.size>2099200){$('error').textContent='File exceeds 2 MiB RAM plus header.';return}
 select(await add({name:f.name,bytes:new Uint8Array(await f.arrayBuffer())},true))
}
$('save').onclick=()=>download(new Blob([JSON.stringify({...report,hardware,profile},null,2)],{type:'application/json'}),'RetroPort-'+selected.id.slice(0,8)+'.json')
$('assist').onclick=async()=>{
 const current=report
 $('answer').textContent='Consulting local model…'
 try{
  const r=await fetch('/assist',{method:'POST',body:JSON.stringify({operations:report.operations,issues:report.issues.slice(0,8),dependencies:report.dependencies})})
  if(!r.ok)throw Error()
  const data=await r.json()
  if(current===report)$('answer').textContent=data.text
 }catch{if(current===report)$('answer').textContent='Local AI unavailable. Set RETRO_MODEL to an installed Ollama model and restart. Deterministic diagnostics remain available.'}
}
$('texture').onchange=async e=>{
 $('image').hidden=$('png').hidden=true
 try{
  const f=e.target.files[0];if(!f)return
  if(f.size>1048596)throw Error('Texture too large')
  const {width,height,data}=tim(new Uint8Array(await f.arrayBuffer()))
  const c=$('image');c.width=width;c.height=height
  c.getContext('2d').putImageData(new ImageData(data,width,height),0,0)
  c.hidden=$('png').hidden=false;$('texmsg').textContent=width+' × '+height
 }catch(err){$('texmsg').textContent=err.message}
}
$('png').onclick=()=>$('image').toBlob(blob=>download(blob,'texture.png'))
window.onkeydown=e=>{
 if(waiting!=null){
  e.preventDefault()
  if(e.code!=='Escape')swap(profile.keys,waiting,e.code)
  waiting=null;save();mapping();return
 }
 if(dialog.open&&profile.keys.includes(e.code)){e.preventDefault();keys.add(e.code);gamepad=null}
}
window.onkeyup=e=>keys.delete(e.code)
window.onblur=()=>{keys.clear();if(dialog.open&&!paused)$('pause').click()}
$('screen').onmousemove=e=>{dx+=e.movementX;dy+=e.movementY}
function input(){
 const pad=Array.from(navigator.getGamepads?.()||[]).find(p=>p?.mapping==='standard')
 let bits=0
 const axes=pad?.axes||[]
 profile.keys.forEach((key,i)=>{
  if(keys.has(key))bits|=1<<i
  if(pad?.buttons[profile.pad[i]]?.pressed||[axes[0]<-.4,axes[0]>.4,axes[1]<-.4,axes[1]>.4][i-4]){
   bits|=1<<i;gamepad=pad
  }
 })
 if(!pad)gamepad=null
 const clamp=x=>Math.max(-127,Math.min(127,x))&255
 const analog=clamp(dx||axes[2]*127)|(clamp(dy||axes[3]*127)<<8)
 dx=dy=0
 return [bits,analog]
}
let last,frames,begin,total,peak,previous
function tick(t){
 if(!dialog.open)return
 if(!paused&&t-last>=1000/profile.fps-0.5){
  const step=1000/profile.fps
  last=t-Math.max(0,t-last)%step
  if(t-last>step-0.5)last=t
  try{
   const controls=input(),start=performance.now(),f=vm.frame(...controls)
   total+=performance.now()-start
   render(ctx,f.draw)
   const sony=/054c|playstation|dualshock|dualsense/i.test(gamepad?.id)
   const button=i=>gamepad?((sony?['Cross','Circle','Square','Triangle']:[])[profile.pad[i]]||xbox[profile.pad[i]]):profile.keys[i].replace(/^Key/,'')
   const msg=({1:'Press '+button(0)+' to start',2:'Game over · '+button(0)+' to reset'})[f.prompt]||(f.prompt>=3&&f.prompt<=12?'Press '+button(f.prompt-3):'')
   $('prompt').textContent=[f.score==null?'':'Score '+f.score,msg,selected.help?button(4)+' / '+button(5)+' to move':''].filter(Boolean).join('   ·   ')
   frames++;peak=Math.max(peak,t-previous);previous=t
   if(t-begin>=1000){
    const fps=Math.round(frames*1000/(t-begin)),cpuMs=+(total/frames).toFixed(3)
    report.performance={fps,cpuMs,maxFrameMs:+peak.toFixed(2),heapBytes:performance.memory?.usedJSHeapSize}
    $('metrics').textContent=fps+' FPS   /   '+cpuMs+' ms CPU   /   '+peak.toFixed(1)+' ms peak frame'
    begin=t;total=frames=peak=0
   }
  }catch(e){
   report.issues.push(e.message+' at PC '+hex(vm.pc));dialog.close();diagnostics();$('error').textContent=report.issues.at(-1);return
  }
 }
 animation=requestAnimationFrame(tick)
}
let animation
dialog.onclose=()=>{cancelAnimationFrame(animation);keys.clear()}
function timer(){last=previous=begin=performance.now();total=frames=peak=0}
$('launch').onclick=()=>{
 vm=engine.create();paused=false;gamepad=null;dx=dy=0;keys.clear()
 $('game').textContent=selected.name;$('pause').textContent='Pause'
 $('metrics').textContent=$('prompt').textContent=''
 $('screen').style.setProperty('--width',profile.scale*320+'px')
 ctx.clearRect(0,0,320,240);dialog.showModal();timer();animation=requestAnimationFrame(tick)
}
$('pause').onclick=()=>{paused=!paused;$('pause').textContent=paused?'Resume':'Pause';timer()}
$('close').onclick=()=>dialog.close()
hardware={...await info,renderer:ext&&gl.getParameter(ext.UNMASKED_RENDERER_WEBGL),display:screen.width+' × '+screen.height,api:gl?'Canvas 2D · WebGL 2 available':'Canvas 2D'}
showHardware()
for(const [name,help] of [['Neon Drift','Dodge the red blocks. Survive as many waves as you can.'],['Solar Catch','Catch the gold cells before they slip past your ship.']]){
 const r=await fetch('/tests/web-games/'+name+'.exe')
 await add({name,help,bytes:new Uint8Array(await r.arrayBuffer())})
}
select(library[0])
if(db){
 const q=db.transaction('games').objectStore('games').getAll()
 q.onsuccess=async()=>{for(const g of q.result)await add(g,false,true)}
}
