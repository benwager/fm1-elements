// SPDX-License-Identifier: GPL-3.0-only
// Build a four-layer loop in the real emulator, save it and start again.
const assert=require('node:assert/strict'),fs=require('node:fs')
const module_=new WebAssembly.Module(fs.readFileSync('build/web/firmware.wasm'))
const FX=2,SEL=3,GLO=7,HOME=8,SAVE=9,PLAY=12,REC=13,PRESETS=6
let w
const start=()=>{w=new WebAssembly.Instance(module_).exports}
let peak=0
function run(ms) {
  for(let t=0;t<ms;t+=1024/44.1) {
    w.web_render(1024)
    const l=new Float32Array(w.memory.buffer,w.web_out_l(),1024)
    for(const x of l) { assert(Number.isFinite(x) && Math.abs(x)<=1); peak=Math.max(peak,Math.abs(x)) }
  }
}
const tap=b=>{w.web_buttons(1<<b);run(50);w.web_buttons(0);run(60)}
const turn=(e,n)=>{w.web_encoder(e,n);run(60)}
const loud=ms=>{peak=0;run(ms);return peak}
const picture=()=>Buffer.from(new Uint8Array(w.memory.buffer,w.web_fb()+20*480,150*480)).toString('base64')
const lamp=b=>w.web_led_buttons()>>b&1
start(); w.web_boot(); run(2000)
assert(loud(300)<0.001)
for(let k=0;k<4;k++) {
  if(k) { turn(PRESETS,1); run(1400) }
  tap(REC); assert(lamp(PLAY))
  if(!k) run(2300)
  const chord=k>1?1|4|16:1
  for(let i=0;i<4;i++) { w.web_keys(chord); run(300); w.web_keys(0); run(700) }
  tap(REC)
}
const level=loud(4000); assert(level>0.1,'loop level '+level)
const a=picture(); run(700); assert.notEqual(a,picture(),'the picture follows the loop')
w.web_buttons(1<<FX); run(300); w.web_keys(1<<6); run(300); assert(w.web_led_keys()); w.web_keys(0); w.web_buttons(0); run(100)
tap(PLAY); assert(!lamp(PLAY)); run(9000); assert(loud(300)<0.01)
tap(SAVE); run(200)
const len=w.web_store_len(),size=12276,kept=new Uint8Array(w.memory.buffer,w.web_store(),size).slice()
assert(kept.some(x=>x && x!==255))
const boot=bytes=>{start();new Uint8Array(w.memory.buffer,w.web_store(),size).set(bytes);w.web_store_set_len(len);w.web_boot();run(1800)}
boot(kept); tap(PLAY); const again=loud(4000); console.log('level',level,'after restart',again)
assert(Math.abs(again-level)<level/2,'the saved loop plays after a restart')
const broken=kept.slice(); for(let i=0;i<size;i+=7) broken[i]^=0x55
boot(broken); tap(PLAY); assert(loud(3000)<0.05,'a damaged save is ignored')
console.log('Four layers, pictures, pads, save and restart passed')
