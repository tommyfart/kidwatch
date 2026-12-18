import base64
core=open('core.js').read(); b=base64.b64encode(open('../kidwatch.bin','rb').read()).decode()
page='''<!doctype html><meta charset="utf-8"><title>Kidwatch emulator</title>
<meta name="claude:search" content="A browser emulator of a kids smartwatch firmware for the PineTime. Tap and swipe the round-cornered screen and press the side button to use the clock, apps and games.">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<style>:root{--bg:#dff3ff;--ink:#14264a;--case:#ff6b4a;--strap:#ffc53d;color-scheme:light}
@media(prefers-color-scheme:dark){:root:not([data-theme=light]){--bg:#101a33;--ink:#e8f2ff;color-scheme:dark}}
:root[data-theme=dark]{--bg:#101a33;--ink:#e8f2ff;color-scheme:dark}
:root{padding:env(safe-area-inset-top,0) 0 env(safe-area-inset-bottom,0)}
body{margin:0;background:var(--bg);color:var(--ink);font:16px system-ui,sans-serif;display:flex;flex-direction:column;align-items:center;gap:12px;padding:16px}
.strap{width:150px;height:46px;background:var(--strap);margin:-12px 0;border-radius:14px}
.case{position:relative;background:var(--case);padding:22px;border-radius:56px;z-index:1}
.glass{background:#000;border-radius:34px;padding:12px}
canvas{display:block;width:min(264px,64vw);aspect-ratio:1;touch-action:none;cursor:pointer}
#side{position:absolute;right:-16px;top:40%;width:22px;height:64px;border:0;border-radius:8px;background:var(--strap);cursor:pointer}
.row{display:flex;flex-wrap:wrap;gap:8px;justify-content:center}
.row button{font:inherit;color:inherit;background:none;border:2px solid currentColor;border-radius:20px;padding:6px 14px;cursor:pointer}
.buzz{animation:b .1s infinite}@keyframes b{50%{transform:translateX(4px)}}@media(prefers-reduced-motion:reduce){.buzz{animation:none;outline:4px dashed var(--ink)}}
p{max-width:34em;text-align:center;margin:0}</style>
<div class="strap"></div>
<div class="case" id="case"><div class="glass"><canvas id="c" width="240" height="240" aria-label="Watch screen"></canvas></div><button id="side" aria-label="Side button"></button></div>
<div class="strap"></div>
<div class="row"><button id="skip">Skip 1 minute</button><button id="chg">Plug in charger</button><button id="rst">Restart</button><button id="wipe">Erase settings</button></div>
<p id="st" role="status"></p>
<p>Tap and swipe the screen. The yellow side button (or the space bar) opens the menu.</p>
<script>
''' + core + '''
const BIN=Uint8Array.from(atob("''' + b + '''"),c=>c.charCodeAt(0)),$=i=>document.getElementById(i),KEY="kidwatch-flash";
const w=Watch(BIN),cv=$("c"),cx=cv.getContext("2d"),img=cx.createImageData(240,240);
try{const s=JSON.parse(localStorage.getItem(KEY));if(s)w.flash.set(s,0x7e000)}catch(e){}
let dead=false,down=false,target=w.cycles,last=performance.now();
function run(c){if(dead)return;try{w.run(c,4e6)}catch(e){dead=true;$("st").textContent="Emulator stopped: "+e.message}}
function frame(t){target+=Math.min(t-last,100)*20000;last=t;run(target);if(target>w.cycles+2e7)target=w.cycles;
 if(w.dirty){w.dirty=false;w.fb.forEach((c,i)=>img.data.set([c>>11<<3,(c>>5&63)<<2,(c&31)<<3,255],i*4));cx.putImageData(img,0,0)}
 cv.style.opacity=[0,.6,.85,1][w.light];$("case").classList.toggle("buzz",w.motor);
 if(!dead)$("st").textContent=(w.light?"Screen on":"Screen asleep")+(w.motor?", vibrating":"");
 if(w.saved){w.saved=false;try{localStorage.setItem(KEY,JSON.stringify([...w.flash.subarray(0x7e000,0x7e040),...Array(4032).fill(255),...w.flash.subarray(0x7f000,0x7f040)]))}catch(e){}}
 requestAnimationFrame(frame)}
const at=(e,d)=>{const r=cv.getBoundingClientRect(),f=v=>Math.max(0,Math.min(239,Math.floor(v*240/r.width)));if(w.touches.length>6&&d)w.touches.pop();w.touches.push({x:f(e.clientX-r.left),y:f(e.clientY-r.top),down:d})};
cv.onpointerdown=e=>{down=true;cv.setPointerCapture(e.pointerId);at(e,true)};
cv.onpointermove=e=>{if(down)at(e,true)};cv.onpointerup=cv.onpointercancel=e=>{if(down){down=false;at(e,false)}};
const press=()=>{w.button=true;setTimeout(()=>w.button=false,120)};$("side").onclick=press;
onkeydown=e=>{if(e.code=="Space"&&!e.repeat){e.preventDefault();press()}};
$("skip").onclick=()=>{const end=w.cycles+60*100*200000;for(let i=0;i<50&&w.cycles<end&&!dead;i++)run(end);target=w.cycles};
$("chg").onclick=e=>{w.charging=!w.charging;e.target.textContent=w.charging?"Unplug charger":"Plug in charger"};
$("rst").onclick=()=>{w.reset(true);dead=false;target=w.cycles};
$("wipe").onclick=()=>{w.flash.fill(255,0x7e000);try{localStorage.removeItem(KEY)}catch(e){}w.reset(false);dead=false;target=w.cycles};
requestAnimationFrame(frame);
</script>'''
open('kidwatch-emulator.html','w').write(page)
