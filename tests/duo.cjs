// SPDX-License-Identifier: GPL-3.0-only
// Two emulator windows find each other and play one loop.
const assert=require('node:assert/strict'),fs=require('node:fs')
const mod=new WebAssembly.Module(fs.readFileSync('build/web/firmware.wasm'))
const SEL=3,GLO=7,PLAY=12,REC=13,PRESETS=6,SELECT=0
const units=[0,1].map(()=>{const w=new WebAssembly.Instance(mod).exports;w.web_boot();return w})
const [a,b]=units
function run(ms) {
  for(let t=0;t<ms;t+=512/44.1) {
    for(const w of units) w.web_render(512)
    for(const [s,d] of [[a,b],[b,a]]) for(let m;(m=s.web_air_out());) d.web_air_in(m)
  }
}
const tap=(w,n)=>{w.web_buttons(1<<n);run(50);w.web_buttons(0);run(60)}
const hold=(w,n,ms)=>{w.web_buttons(1<<n);run(ms);w.web_buttons(0);run(60)}
const turn=(w,e,n)=>{w.web_encoder(e,n);run(60)}
const level=w=>{let p=0;for(let i=0;i<200;i++){run(12);const l=new Float32Array(w.memory.buffer,w.web_out_l(),512);for(const x of l)p=Math.max(p,Math.abs(x))}return p}
const lamp=(w,n)=>w.web_led_buttons()>>n&1
const shots=[]
const shot=w=>shots.push(Buffer.from(new Uint8Array(w.memory.buffer,w.web_fb(),115200)))
run(2000)
tap(a,REC); run(2200)
for(const k of [1,2,4,2]) { a.web_keys(k); run(120); a.web_keys(0); run(400) }
tap(a,REC); assert(level(a)>.05); assert(level(b)<.001,'alone, B is silent')
turn(b,SELECT,9); run(100); shot(b)
b.web_buttons(1<<GLO); run(700); shot(b); run(100); b.web_buttons(0); run(2500)
assert(lamp(a,GLO)&&lamp(b,GLO)&&lamp(b,PLAY),'linked and playing'); assert(level(b)>.05,'B plays the loop of A')
turn(b,PRESETS,5); turn(a,PRESETS,8); run(1500); b.web_keys(21); a.web_keys(4); run(300); shot(b)
turn(a,SELECT,9); run(200); shot(a)
tap(b,REC); run(200); shot(a); b.web_keys(0); a.web_keys(0); run(300); tap(b,REC)
hold(b,GLO,800); run(500); assert(!lamp(b,PLAY)&&lamp(a,PLAY)); shot(b)
assert(level(b)<.02,'B is alone again')
if(process.argv[2]) fs.writeFileSync(process.argv[2],Buffer.concat(shots))
console.log('two windows joined, played together and parted')
