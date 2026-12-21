"""Verify paired GPU tests and package unmodified lossless captures in a local comparison."""
from pathlib import Path
import re,base64
root=Path(__file__).resolve().parent/'texture'
page="""<!doctype html><html lang="en"><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>RetroPort · Texture comparison</title>
<style>
body{margin:0;background:#101217;color:#eeeef4;font:16px/1.5 system-ui}main{max-width:960px;margin:auto;padding:24px}header{color:#8de6cc;font-weight:700;letter-spacing:3px}h1{margin:4px 0;font-size:30px}p{color:#b5c0d0;margin:8px 0 20px}
section{margin:30px 0 64px}h2{font-size:23px;margin:0}button{background:#272d39;border:1px solid #424956;color:white;border-radius:7px;padding:8px 14px;cursor:pointer}button:hover{border-color:#8de6cc}nav{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:8px 0}
figure{margin:0;position:relative;aspect-ratio:4/3;overflow:hidden;--split:50%;background:#000}
img{position:absolute;inset:0;width:100%;transform-origin:var(--focus);pointer-events:none}figure.zoom img{transform:scale(3);image-rendering:pixelated}aside{position:absolute;inset:0;clip-path:inset(0 0 0 var(--split))}i{position:absolute;left:var(--split);height:100%;width:2px;background:#87efd2;pointer-events:none}input{width:100%;accent-color:#87efd2;margin:14px 0}small{color:#b5c0d0}a{color:#87efd2}
</style><main><header>RETROPORT / PS1</header><h1>Texture sampling comparison</h1>
<p>Drag the slider to reveal either render. Both sides use the same save, frame, 640 × 480 rendering and 960 × 720 output. Zoom in to inspect clothing and surface detail.</p>"""
for prefix,name,title,focus in [('cbdaa','SilentHill','Silent Hill','56% 52%'),('5295','RE2','Resident Evil 2','44% 59%')]:
 folder,=root.glob(prefix+'*')
 pair=[]
 for mode in ['before','after']:
  log=(folder/mode/'compat-test.log').read_text()
  assert 'frames=500' in log and 'ERROR' not in log
  trace=re.findall(r'Texture test (\d+) RAM=(\d+) src=640x480 changed=(\d+)',log)
  assert len(trace)==4 and all((int(n)>0)==(mode=='after') for _,_,n in trace)
  pair.append([(i,h) for i,h,n in trace])
 assert pair[0]==pair[1]
 imgs=[]
 for mode in ['before','after']:
  data=(root/f'{name}-119-{mode}.png').read_bytes()
  imgs.append('data:image/png;base64,'+base64.b64encode(data).decode())
 assert imgs[0]!=imgs[1]
 print(title,'PASS',len(pair[0]),'matched frames')
 page+=f"""<section><nav><h2>{title}</h2><button onclick="this.closest('section').querySelector('figure').classList.toggle('zoom');this.textContent=this.textContent=='Zoom 3×'?'Full frame':'Zoom 3×'">Zoom 3×</button></nav>
 <nav><small>BEFORE · Enhanced 2x</small><small>AFTER · AI textures 2x</small></nav>
 <figure style="--focus:{focus}"><img alt="{title} before" src="{imgs[0]}"><aside><img alt="{title} after" src="{imgs[1]}"></aside><i></i></figure>
 <input type="range" aria-label="{title} comparison" value="50" oninput="this.previousElementSibling.style.setProperty('--split',this.value+'%')">
 <nav><button onclick="this.parentNode.previousElementSibling.value=100;this.parentNode.previousElementSibling.oninput()">Before only</button><small>Frame 119</small><button onclick="this.parentNode.previousElementSibling.value=0;this.parentNode.previousElementSibling.oninput()">After only</button></nav></section>"""
(root/'compare.html').write_text(page+'</main></html>',encoding='utf-8')
