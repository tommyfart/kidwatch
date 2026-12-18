function Watch(bin){
const flash=new Uint8Array(0x80000).fill(255),ram=new Uint8Array(0x10000),uicr=new Uint8Array(0x1000).fill(255);flash.set(bin);
const F=new DataView(flash.buffer),R=new DataView(ram.buffer),U=new DataView(uicr.buffer),io=new Map(),r=new Uint32Array(16);
let N=0,Z=0,C=0,V=0,it=0,pc=0;const TICK=200000,G=a=>io.get(a)||0;
const w={fb:new Uint16Array(57600),cycles:0,button:false,charging:false,battery:3900,touches:[],out:0,flash,dirty:true,saved:false,flash,
 get light(){return [14,22,23].filter(p=>!(w.out>>>p&1)).length},get motor(){return !(w.out>>>16&1)}};
let tp={x:0,y:0,down:false},cmd=0,arg=[],win=[0,239,0,239],cx=0,cy=0,hi=-1;
function lcd(b){if(!(w.out>>>18&1)){cmd=b;arg=[];if(b==0x2c){cx=win[0];cy=win[2];hi=-1}return}
 if(cmd==0x2a||cmd==0x2b){arg.push(b);if(arg.length==4){const o=cmd==0x2a?0:2;win[o]=arg[0]<<8|arg[1];win[o+1]=arg[2]<<8|arg[3]}}
 else if(cmd==0x2c){if(hi<0){hi=b;return}if(cx<240&&cy<240)w.fb[cy*240+cx]=hi<<8|b;hi=-1;w.dirty=true;if(++cx>win[1]){cx=win[0];cy++}}}
function rd(a,n){a>>>=0;let v,o;
 if(a<0x80000){v=F;o=a}else if(a>=0x20000000&&a<0x20010000){v=R;o=a-0x20000000}else if(a>=0x10001000&&a<0x10002000){v=U;o=a-0x10001000}
 else{if(a==0x50000510)return ((w.button?1<<13:0)|(w.charging?0:1<<19))>>>0;if(a==0x40011504)return Math.floor(w.cycles/TICK)&0xffffff;
  if(a==0x4001e400||a==0x40000104)return 1;if(a==0x10000060)return 0x1234;if(a==0x10000064)return 0x5678;return G(a)>>>0}
 return n==4?v.getUint32(o,true):n==2?v.getUint16(o,true):v.getUint8(o)}
function wr(a,x,n){a>>>=0;x>>>=0;
 if(a>=0x20000000&&a<0x20010000){const o=a-0x20000000;n==4?R.setUint32(o,x,true):n==2?R.setUint16(o,x,true):R.setUint8(o,x);return}
 if(a<0x80000||(a>=0x10001000&&a<0x10002000)){if(G(0x4001e504)!=1)throw Error('write to locked flash '+a.toString(16));const v=a<0x80000?F:U,o=a&(a<0x80000?0x7ffff:0xfff);v.setUint32(o,v.getUint32(o,true)&x,true);w.saved=true;return}
 io.set(a,x);
 if(a==0x50000508)w.out=(w.out|x)>>>0;else if(a==0x5000050c)w.out=(w.out&~x)>>>0;
 else if(a==0x4001e508){flash.fill(255,x,x+4096);w.saved=true}
 else if(a==0x40003010){const p=G(0x40003544)-0x20000000,c=G(0x40003548);for(let i=0;i<c;i++)lcd(ram[p+i]);io.set(0x40003118,1)}
 else if(a==0x40004008){const p=G(0x40004534)-0x20000000,up=tp.down?0:1;ram.set([0,0,up?0:1,(up?0x40:0x80),tp.x,0,tp.y],p);io.set(0x40004104,1)}
 else if(a==0x40007000)io.set(0x40007100,1);else if(a==0x40007004){R.setInt16(G(0x4000762c)-0x20000000,Math.round(w.battery*4096/6000),true);io.set(0x40007104,1)}
 else if(a==0x40007008)io.set(0x40007114,1);
 else if(a==0xe000ed0c&&x==0x05fa0004)w.reset(true)}
w.reset=soft=>{if(!soft)ram.fill(0);io.clear();w.out=0;r.fill(0);r[13]=F.getUint32(0,true);pc=F.getUint32(4,true)&~1;it=0;r.jumped=true};
const nz=x=>{N=x>>>31;Z=x>>>0==0?1:0;return x>>>0};
function add(a,b,c,s){const u=(a>>>0)+(b>>>0)+c,x=u>>>0;if(s){nz(x);C=u>0xffffffff?1:0;V=(~(a^b)&(a^x))>>>31}return x}
function shift(v,t,n,s){let c=C,x=v>>>0;if(t==3&&n==0){x=(v>>>1|C<<31)>>>0;c=v&1}else if(n){
 if(t==0){c=n<=32?(v>>>(32-n))&1:0;x=n<32?v<<n>>>0:0}else if(t==1){c=n<=32?(v>>>(n-1))&1:0;x=n<32?v>>>n:0}
 else if(t==2){c=(v>>Math.min(n-1,31))&1;x=(v>>Math.min(n,31))>>>0}else{const m=n&31;x=(v>>>m|v<<(32-m))>>>0;c=x>>>31}}
 if(s)C=c;return x}
const immShift=(v,t,n,s)=>shift(v,t,n||(t==1||t==2?32:0),s);
function cond(c){const t=[Z,C,N,V,C&&!Z,N==V,!Z&&N==V,1][c>>1];return c&1&&c!=15?!t:!!t}
const sx=(v,b)=>v<<(32-b)>>(32-b);
const jump=a=>{pc=(a&~1)>>>0;r.jumped=true};
const set=(d,x)=>{d==15?jump(x):r[d]=x};
function load(a,size,signed){const x=rd(a,size);return signed?sx(x,size*8)>>>0:x}
function multi(list,base,up,before,isLoad,wb){let n=0;for(let i=0;i<16;i++)n+=list>>i&1;let a=up?r[base]+(before?4:0):r[base]-4*n+(before?0:4);const end=up?r[base]+4*n:r[base]-4*n;let target=null;
 for(let i=0;i<16;i++)if(list>>i&1){if(isLoad){const x=rd(a,4);if(i==15)target=x;else r[i]=x}else wr(a,r[i],4);a+=4}
 if(wb&&!(isLoad&&list>>base&1))r[base]=end;if(target!==null)jump(target)}
function alu(op,a,b,d,n,s){let x;switch(op){
 case 0:x=a&b;break;case 1:x=a&~b;break;case 2:x=n==15?b:a|b;break;case 3:x=n==15?~b:a|~b;break;case 4:x=a^b;break;
 case 8:x=add(a,b,0,s);break;case 10:x=add(a,b,C,s);break;case 11:x=add(a,~b,C,s);break;case 13:x=add(a,~b,1,s);break;case 14:x=add(~a,b,1,s);break;
 default:throw Error('alu '+op)}
 if(s&&op<8)nz(x);if(d!=15)r[d]=x}
function t16(o,s){const d=o&7,m=o>>3&7,k=o>>6&7,i8=o&255,h=o>>8&7;
 switch(o>>11){
 case 0:case 1:case 2:{const x=immShift(r[m],o>>11,o>>6&31,s);r[d]=x;if(s)nz(x);return}
 case 3:{const b=o&0x400?k:r[k];r[d]=add(r[m],o&0x200?~b:b,o&0x200?1:0,s);return}
 case 4:r[h]=i8;if(s)nz(i8);return;case 5:add(r[h],~i8,1,true);return;case 6:r[h]=add(r[h],i8,0,s);return;case 7:r[h]=add(r[h],~i8,1,s);return;
 case 8:if(o&0x400){const rm=o>>3&15,rdn=d|(o>>4&8),v=rm==15?pc+4:r[rm],q=o>>8&3;
   if(q==0)set(rdn,((rdn==15?pc+4:r[rdn])+v)>>>0);else if(q==1)add(r[rdn],~v,1,true);else if(q==2)set(rdn,v);else{if(o&128)r[14]=(pc+2)|1;jump(v)}return}
  {const q=o>>6&15,a=r[d],b=r[m];let x;
   if(q==2||q==3||q==4||q==7){x=shift(a,{2:0,3:1,4:2,7:3}[q],b&255,s);r[d]=x;if(s)nz(x);return}
   if(q==5){r[d]=add(a,b,C,s);return}if(q==6){r[d]=add(a,~b,C,s);return}if(q==9){r[d]=add(~b,0,1,s);return}
   if(q==10){add(a,~b,1,true);return}if(q==11){add(a,b,0,true);return}
   x=(q==0||q==8)?a&b:q==1?a^b:q==12?a|b:q==13?Math.imul(a,b):q==14?a&~b:~b;x>>>=0;if(q!=8)r[d]=x;if(s||q==8)nz(x);return}
 case 9:r[h]=rd(((pc+4)&~3)+i8*4,4);return;
 case 10:case 11:{const q=o>>9&7,a=(r[m]+r[k])>>>0;if(q<3)wr(a,r[d],[4,2,1][q]);else r[d]=load(a,[0,0,0,1,4,2,1,2][q],q==3||q==7);return}
 case 12:case 13:case 14:case 15:case 16:case 17:{const q=o>>11,size=q<14?4:q<16?1:2,a=r[m]+(o>>6&31)*size;q&1?r[d]=rd(a,size):wr(a,r[d],size);return}
 case 18:wr(r[13]+i8*4,r[h],4);return;case 19:r[h]=rd(r[13]+i8*4,4);return;case 20:r[h]=((pc+4)&~3)+i8*4;return;case 21:r[h]=r[13]+i8*4;return;
 case 22:case 23:
  if((o&0xff00)==0xb000){r[13]+=(o&128?-1:1)*(o&127)*4;return}
  if((o&0xf500)==0xb100){if((r[d]==0)!=!!(o&0x800))jump(pc+4+((o>>3&31)|(o>>4&32))*2);return}
  if((o&0xff00)==0xb200){r[d]=[sx(r[m],16),sx(r[m],8),r[m]&0xffff,r[m]&255][o>>6&3];return}
  if((o&0xfe00)==0xb400){multi(i8|(o&256?1<<14:0),13,false,true,false,true);return}
  if((o&0xfe00)==0xbc00){multi(i8|(o&256?1<<15:0),13,true,false,true,true);return}
  if((o&0xff00)==0xbf00){if(o&15)it=i8;else if(o==0xbf20){w.cycles=(Math.floor(w.cycles/TICK)+1)*TICK;w.tick()}return}
  break;
 case 24:multi(i8,h,true,false,false,true);return;case 25:multi(i8,h,true,false,true,true);return;
 case 26:case 27:{const c=o>>8&15;if(c>=14)break;if(cond(c))jump(pc+4+sx(i8,8)*2);return}
 case 28:jump(pc+4+sx(o&0x7ff,11)*2);return}
 throw Error('opcode '+o.toString(16)+' at '+pc.toString(16))}
function t32(a,b){const n=a&15,d=b>>8&15,m=b&15,t=b>>12,s=!!(a&16),imm12=(a&0x400)<<1|(b>>4&0x700)|(b&255);
 const bad=()=>{throw Error('opcode '+a.toString(16)+' '+b.toString(16)+' at '+pc.toString(16))};
 if((a&0xfe40)==0xe800){const q=a>>7&3;if(q==1||q==2){multi(b,n,q==1,q==2,s,!!(a&32));return}bad()}
 if((a&0xfe40)==0xe840){
  if((a&0xfff0)==0xe8d0&&(b&0xffe0)==0xf000){const h=b&16,i=r[m],base=n==15?pc+4:r[n];jump(pc+4+2*rd(base+(h?i*2:i),h?2:1));return}
  if(!(a&0x120))bad();const off=(b&255)*4*(a&128?1:-1),base=n==15?(pc+4)&~3:r[n],ad=a&256?base+off:base;
  if(s){const x=rd(ad,4),y=rd(ad+4,4);if(a&32)r[n]=base+off;r[t]=x;r[d]=y}else{wr(ad,r[t],4);wr(ad+4,r[d],4);if(a&32)r[n]=base+off}return}
 if((a&0xfe00)==0xea00){const v=immShift(r[m],b>>4&3,(b>>10&28)|(b>>6&3),s&&(a>>5&15)<8);
  if((a>>5&15)==6)bad();alu(a>>5&15,n==15?0:r[n],v,d,n,s);return}
 if((a&0xf800)==0xf000&&b&0x8000){const S=a>>10&1,J1=b>>13&1,J2=b>>11&1;
  if(b&0x5000){const off=sx((S<<24)|((J1^S^1)<<23)|((J2^S^1)<<22)|((a&0x3ff)<<12)|((b&0x7ff)<<1),25);if(b&0x4000)r[14]=(pc+4)|1;jump(pc+4+off);return}
  const c=a>>6&15;if(c<14){if(cond(c))jump(pc+4+sx((S<<20)|(J2<<19)|(J1<<18)|((a&63)<<12)|((b&0x7ff)<<1),21));return}
  if((a&0xfff0)==0xf3b0)return;bad()}
 if((a&0xfa00)==0xf000){let v;if(!(imm12>>10)){const x=imm12&255;v=[x,x|x<<16,x<<8|x<<24,x|x<<8|x<<16|x<<24][imm12>>8]>>>0}else{const x=128|(imm12&127),k=imm12>>7;v=(x>>>k|x<<(32-k))>>>0;if(s&&(a>>5&15)<8)C=v>>>31}
  alu(a>>5&15,n==15?0:r[n],v,d,n,s);return}
 if((a&0xfa00)==0xf200){const q=a>>4&31,v=n==15?(pc+4)&~3:r[n],i16=(n<<12)|imm12,lsb=(b>>10&28)|(b>>6&3),wm=b&31;
  if(q==0)r[d]=v+imm12;else if(q==10)r[d]=v-imm12;else if(q==4)r[d]=i16;else if(q==12)r[d]=(r[d]&0xffff)|i16<<16;
  else if(q==20)r[d]=sx(r[n]>>>lsb,wm+1);else if(q==28)r[d]=(r[n]>>>lsb)&(0xffffffff>>>(31-wm));
  else if(q==22){const mask=((0xffffffff>>>(31-wm+lsb))<<lsb)>>>0;r[d]=(r[d]&~mask)|(n==15?0:(r[n]<<lsb)&mask)}else bad();return}
 if((a&0xfe00)==0xf800){const size=[1,2,4][a>>5&3],signed=!!(a&256);let ad,wb=null;
  if(n==15)ad=((pc+4)&~3)+(a&128?1:-1)*(b&0xfff);else if(a&128)ad=r[n]+(b&0xfff);
  else if(b&0x800){const off=(b&0x200?1:-1)*(b&255),moved=r[n]+off;ad=b&0x400?moved:r[n];if(b&0x100)wb=moved}else ad=r[n]+(r[m]<<(b>>4&3));
  ad>>>=0;if(s){if(t==15&&size<4)return;const x=load(ad,size,signed);if(wb!==null)r[n]=wb;set(t,x)}else{wr(ad,r[t],size);if(wb!==null)r[n]=wb}return}
 if((a&0xff80)==0xfa00&&(b&0xf0)==0){const x=shift(r[n],a>>5&3,r[m]&255,s);r[d]=x;if(s)nz(x);return}
 if((a&0xff80)==0xfa00&&b&128){const k=a>>4&7,ro=(b>>4&3)*8,v=shift(r[m],3,ro,false),x=[sx(v,16),v&0xffff,0,0,sx(v,8),v&255][k];r[d]=(n==15?0:r[n])+x;return}
 if((a&0xfff0)==0xfab0){r[d]=Math.clz32(r[m]);return}
 if((a&0xfff0)==0xfb00){const p=Math.imul(r[n],r[m]);r[d]=(b&16)?r[t]-p:p+(t==15?0:r[t]);return}
 if((a&0xfff0)==0xfb10){r[d]=Math.imul(sx(r[n]>>>(b&32?16:0),16),sx(r[m]>>>(b&16?16:0),16))+(t==15?0:r[t]);return}
 if((a&0xff80)==0xfb80){const q=a>>4&7;if(q==1||q==3){const x=q==1?r[n]|0:r[n],y=q==1?r[m]|0:r[m];r[d]=x&&y?(q==1?Math.trunc(x/y):Math.floor(x/y)):0;return}
  const signed=!(a&32),big=v=>signed?BigInt(v|0):BigInt(v);let p=big(r[n])*big(r[m]);if(a&64)p+=BigInt(r[d])<<32n|BigInt(r[t]);r[t]=Number(BigInt.asUintN(32,p));r[d]=Number(BigInt.asUintN(32,p>>32n));return}
 bad()}
w.tick=()=>{if(!G(0x40006100)&&w.touches.length){tp=w.touches.shift();io.set(0x40006100,1)}};
w.run=(until,budget)=>{while(w.cycles<until&&budget-->0){const o=F.getUint16(pc,true),inIt=it&15,wide=o>>11>=29;let go=true;
  if(inIt){go=cond(it>>4);it=(it&7)?(it&0xe0)|((it<<1)&31):0}
  r.jumped=false;if(go){wide?t32(o,F.getUint16(pc+2,true)):t16(o,!inIt)}if(!r.jumped)pc+=wide?4:2;w.cycles++}};
w.reset();return w}
