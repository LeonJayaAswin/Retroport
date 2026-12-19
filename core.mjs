export const hex=n=>'0x'+(n>>>0).toString(16).padStart(8,'0')
const size=2097152, mask=0x1fffffff
function physical(a){
 const seg=a>>>29
 if(![0,4,5].includes(seg))throw Error('Invalid address '+hex(a))
 return a&mask
}
export function analyze(bytes){
 const v=new DataView(bytes.buffer,bytes.byteOffset,bytes.length)
 const tag=new TextDecoder().decode(bytes.slice(0,8))
 if(tag!=='PS-X EXE')throw Error(tag.startsWith('\x7fELF')?'ELF executable • PS2 and PS3 builds are unsupported':'Expected an unpacked PS-X EXE. Disc images and archives are unsupported.')
 if(bytes.length<2048)throw Error('Truncated PS-X header')
 const word=i=>v.getUint32(i,true), entry=word(16), base=physical(word(24)), length=word(28)
 if(!length||length%4||base%4||base+length>size||length>bytes.length-2048)throw Error('Invalid or truncated RAM segment')
 const report={format:tag,cpu:'MIPS I · little endian',entry:hex(entry),load:hex(word(24)),bytes:length,operations:{},issues:[],dependencies:[],instructions:0}
 const code=new Map(), todo=[physical(entry)], slots=new Set(), normal=new Set()
 while(todo.length){
  const item=todo.pop(), delayed=typeof item==="object", pc=delayed?item.slot:item
  if(code.has(pc)){
   if(!delayed&&!normal.has(pc)&&code.get(pc).target===undefined)todo.push(pc+4)
   if(!delayed)normal.add(pc)
   continue
  }
  if(!delayed)normal.add(pc)
  if(pc%4||pc<base||pc>=base+length){report.issues.push('Outside code segment at '+hex(pc));break}
  if(code.size>=65536){report.issues.push('Static analysis exceeds 65536 instructions');break}
  const w=word(2048+pc-base), op=w>>>26, a=w>>>21&31,b=w>>>16&31,d=w>>>11&31,k=w>>>6&31,u=w&65535,i=w<<16>>16
  let name,run,target
  function set(n,dest,fn){name=n;run=m=>{m.r[dest]=fn(m.r)}}
  function branch(n,t,cond){name=n;target=t;run=m=>{m.next=cond(m.r)?t:pc+8}}
  if(!op){
   switch(w&63){
    case 0:set(w?'SLL':'NOP',d,r=>r[b]<<k);break
    case 2:set('SRL',d,r=>r[b]>>>k);break
    case 3:set('SRA',d,r=>r[b]>>k);break
    case 33:set('ADDU',d,r=>r[a]+r[b]);break
    case 35:set('SUBU',d,r=>r[a]-r[b]);break
    case 36:set('AND',d,r=>r[a]&r[b]);break
    case 37:set('OR',d,r=>r[a]|r[b]);break
    case 38:set('XOR',d,r=>r[a]^r[b]);break
    case 42:set('SLT',d,r=>+(r[a]<r[b]));break
    case 43:set('SLTU',d,r=>+((r[a]>>>0)<(r[b]>>>0)));break
   }
  }else switch(op){
   case 2:branch('J',(w&0x3ffffff)*4,()=>true);break
   case 4:branch('BEQ',pc+4+4*i,r=>r[a]===r[b]);break
   case 5:branch('BNE',pc+4+4*i,r=>r[a]!==r[b]);break
   case 9:set('ADDIU',b,r=>r[a]+i);break
   case 10:set('SLTI',b,r=>+(r[a]<i));break
   case 11:set('SLTIU',b,r=>+((r[a]>>>0)<(i>>>0)));break
   case 12:set('ANDI',b,r=>r[a]&u);break
   case 13:set('ORI',b,r=>r[a]|u);break
   case 14:set('XORI',b,r=>r[a]^u);break
   case 15:set('LUI',b,()=>u<<16);break
   case 35:name='LW';run=m=>{m.load=b;m.value=m.read(m.r[a]+i)};break
   case 43:name='SW';run=m=>m.write(m.r[a]+i,m.r[b]);break
  }
  if(!run){report.issues.push('Unsupported '+hex(w)+' at '+hex(pc)+' · opcode '+op+(op?'':' function '+(w&63)));continue}
  code.set(pc,{run,target,dest:op===0?d:op>=9&&op<=15?b:-1})
  report.operations[name]=(report.operations[name]||0)+1
  if(target!==undefined){
   slots.add(pc+4);todo.push(target)
   if(op!==2&&!(op===4&&a===b))todo.push(pc+8)
   if(!code.has(pc+4))todo.push({slot:pc+4})
  }else if(!delayed)todo.push(pc+4)
 }
 for(const p of slots)if(code.get(p)?.target!==undefined)report.issues.push('Branch in delay slot at '+hex(p))
 report.instructions=code.size
 if(report.operations.LW)report.dependencies.push('Word reads · RAM / pad bridge')
 if(report.operations.SW)report.dependencies.push('Word writes · RAM / GP0 / frame bridge')
 function create(){
  const ram=new DataView(new ArrayBuffer(size))
  new Uint8Array(ram.buffer).set(bytes.subarray(2048,2048+length),base)
  const r=new Int32Array(32)
  r[28]=word(20);r[29]=r[30]=word(48)+word(52)
  let packet=[],draw=[],prompt=0,done=false
  return {r,pc:physical(entry),load:0,
   read(x){
    const p=physical(x)
    if(p===0x1f802000)return this.pad
    if(p===0x1f80200c)return this.axes
    if(p%4||p>=size)throw Error('Unsupported read '+hex(x))
    return ram.getInt32(p,true)
   },
   write(x,y){
    const p=physical(x)
    if(p===0x1f802004){done=true;return}
    if(p===0x1f802010){this.score=y;return}
    if(p===0x1f802008){prompt=y;return}
    if(p===0x1f801810){
     if(!packet.length&&![2,96,104].includes(y>>>24))throw Error('Unsupported GP0 '+hex(y))
     packet.push(y)
     if(packet.length===(packet[0]>>>24===104?2:3)){
      if(draw.length>=4096)throw Error('Drawing budget exceeded')
      draw.push(packet);packet=[]
     }
     return
    }
    if(p%4||p>=size||code.has(p))throw Error('Invalid or self-modifying write '+hex(x))
    ram.setInt32(p,y,true)
   },
   frame(pad=0,axes=0){
    this.pad=pad;this.axes=axes;done=false;draw=[]
    for(let count=1;count<=200000;count++){
     const inst=code.get(this.pc)
     if(!inst)throw Error('Untranslated PC '+hex(this.pc))
     const {next,load,value}=this
     this.next=undefined;this.load=0
     inst.run(this)
     if(load&&load!==inst.dest)r[load]=value
     r[0]=0;this.pc=next??this.pc+4
     if(done)return {draw,prompt,count,score:this.score}
    }
    throw Error('No frame signal within 200000 instructions. This build needs another runtime interface.')
   }}
 }
 if(!report.issues.length)try{
  const preview=create().frame()
  report.firstFrame={commands:preview.draw.length,prompt:preview.prompt,instructionsExecuted:preview.count}
  report.dependencies.push('RetroPort frame sync')
  if(preview.draw.length)report.dependencies.push('GP0 rectangles')
  if(preview.prompt)report.dependencies.push('Adaptive prompts')
 }catch(e){report.issues.push(e.message)}
 return {report,create}
}
export function render(ctx,draw){
 for(const [color,pos,wh] of draw){
  const fill=color>>>24===2
  const x=fill?pos&1008:pos<<21>>21,y=fill?pos>>>16&511:pos<<5>>21
  const w=wh===undefined?1:fill?((wh&1023)+15)&~15:wh&1023,h=wh===undefined?1:wh>>>16&511
  ctx.fillStyle='rgb('+(color&248)+','+(color>>8&248)+','+(color>>16&248)+')'
  ctx.fillRect(x,y,w,h)
 }
}
export function tim(bytes){
 const v=new DataView(bytes.buffer,bytes.byteOffset,bytes.length)
 if(bytes.length<20||v.getUint32(0,true)!==16||v.getUint32(4,true)!==2)throw Error('Expected a direct-color 16-bit TIM')
 const width=v.getUint16(16,true),height=v.getUint16(18,true),n=width*height
 if(!n||width>1024||height>512||20+n*2>bytes.length||v.getUint32(8,true)!==12+n*2)throw Error('Invalid TIM dimensions')
 const data=new Uint8ClampedArray(n*4)
 for(let j=0;j<n;j++){
  const c=v.getUint16(20+j*2,true)
  for(let b=0;b<3;b++)data[j*4+b]=(c>>(5*b)&31)*255/31
  data[j*4+3]=c?255:0
 }
 return {width,height,data}
}

