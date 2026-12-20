import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {analyze,render,tim} from './core.mjs'
const game=name=>readFileSync('tests/web-games/'+name+'.exe')
function program(...words){
 const bytes=game('Neon Drift')
 bytes.fill(0,2048)
 words.forEach((x,i)=>bytes.writeUInt32LE(x>>>0,2048+i*4))
 return analyze(bytes)
}
const ports=0x3c011f80,end=0xac202004
test('both games survive 10000 frames with input and restart',()=>{
 for(const title of ['Neon Drift','Solar Catch']){
  const {report,create}=analyze(game(title))
  assert.deepEqual(report.issues,[])
  const m=create()
  assert.equal(m.frame().prompt,1)
  let over=0
  for(let i=0;i<10000;i++){
   const f=m.frame(1|(i%100<50?16:32))
   assert.equal(f.draw.length,25)
   if(f.prompt===2)over++
  }
  assert.ok(over>0)
 }
})
test('dodge scores and catch misses',()=>{
 for(const title of ['Neon Drift','Solar Catch']){
  const m=analyze(game(title)).create()
  m.frame();m.frame(1)
  for(let i=0;i<76;i++)m.frame()
  const f=m.frame()
  if(title==='Neon Drift')assert.equal(f.score,1)
  else assert.equal(f.prompt,2)
 }
})
test('gamepad bit moves actual rectangle',()=>{
 const m=analyze(game('Neon Drift')).create()
 m.frame()
 assert.equal(m.frame(33).draw[21][1]&65535,155)
})
test('load delay, signed immediate, zero and branch delay slot',()=>{
 const m=program(ports,0x2402ffff,0xac020010,0x8c030010,0x24640001,0x10620002,0x24650003,0x24060001,end,0x08004000,0).create()
 m.frame()
 assert.deepEqual([...m.r.slice(2,7)],[-1,-1,1,2,0])
 assert.equal(m.r[0],0)
})
test('bad formats and lengths',()=>{
 assert.throws(()=>analyze(Buffer.alloc(0)))
 assert.throws(()=>analyze(game('Solar Catch').subarray(0,2049)))
 assert.throws(()=>analyze(Buffer.from('\x7fELF')),/ELF/)
})
test('reject unsupported reachable code but skip data',()=>{
 assert.match(program(0xffffffff).report.issues[0],/Unsupported/)
 assert.deepEqual(program(ports,end,0x08004000,0,0xffffffff).report.issues,[])
})
test('limits and unmapped I/O',()=>{
 assert.match(program(0x08004000,0).report.issues[0],/frame signal/)
 assert.match(program(ports,0xac202020,end,0x08004000,0).report.issues[0],/write/)
 assert.match(program(ports,0xac201810,end,0x08004000,0).report.issues[0],/GP0/)
})
test('GP0 conversion',()=>{
 const calls=[]
 render({fillRect(...p){calls.push([this.fillStyle,...p])}},[[0x600000ff,0x00020001,0x00040003],[0x0200ff00,17,0x00010011]])
 assert.deepEqual(calls,[['rgb(248,0,0)',1,2,3,4],['rgb(0,248,0)',16,0,32,1]])
})
test('TIM transparent black and opaque red',()=>{
 const b=Buffer.from('100000000200000010000000000000000200010000001f00','hex')
 assert.deepEqual([...tim(b).data],[0,0,0,0,255,0,0,255])
 assert.throws(()=>tim(b.subarray(0,23)))
})
