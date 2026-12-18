const fs=require('fs');eval(fs.readFileSync('core.js','utf8'));
const w=Watch(fs.readFileSync('../kidwatch.bin'));
const run=ms=>w.run(w.cycles+ms*20000,1e9);
const tap=(x,y)=>{w.touches.push({x,y,down:true},{x,y,down:false});run(400)};
const key=()=>{w.button=true;run(100);w.button=false;run(300)};
const shot=n=>{const b=Buffer.alloc(57600*3);w.fb.forEach((c,i)=>b.set([c>>11<<3,(c>>5&63)<<2,(c&31)<<3],i*3));fs.writeFileSync('/tmp/'+n+'.ppm',Buffer.concat([Buffer.from('P6 240 240 255\n'),b]))};
const t0=Date.now();run(1500);shot('a');key();shot('b');tap(200,200);tap(30,90);shot('c');key();tap(120,40);tap(60,140);tap(60,200);run(3000);shot('d');
key();tap(40,120);for(const [x,y] of [[30,70],[210,215],[90,120],[150,215]])tap(x,y);shot('e');key();tap(200,120);run(3000);shot('f');
console.log('light',w.light,'motor',w.motor,'ms',Date.now()-t0,'saved',w.saved);
