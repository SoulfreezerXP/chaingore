// Original deterministic material authoring; run explicitly, not from CI.
import { writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
function authorSurfaces(){
 const N=512,TAU=Math.PI*2;
 const clip=(v,l=0,h=1)=>Math.max(l,Math.min(h,v)),mix=(a,b,t)=>a+(b-a)*t,sm=t=>t*t*(3-2*t);
 function hash(x,y,s){let a=(Math.imul(x+7937,374761393)+Math.imul(y+1947,668265263)+Math.imul(s,1274126177))|0;a=Math.imul(a^(a>>>13),1274126177);return((a^(a>>>16))>>>0)/4294967295}
 function noise(x,y,nx,ny,s){let u=x/N*nx,v=y/N*ny,ix=Math.floor(u),iy=Math.floor(v),fx=sm(u-ix),fy=sm(v-iy);const at=(a,b)=>hash(((a%nx)+nx)%nx,((b%ny)+ny)%ny,s);return mix(mix(at(ix,iy),at(ix+1,iy),fx),mix(at(ix,iy+1),at(ix+1,iy+1),fx),fy)}
 function pngIndexed(pixels,palette){
   const u32=n=>[(n>>>24)&255,(n>>>16)&255,(n>>>8)&255,n&255],join=arrays=>{let out=new Uint8Array(arrays.reduce((s,a)=>s+a.length,0)),o=0;for(let a of arrays){out.set(a,o);o+=a.length}return out};
   const table=Array.from({length:256},(_,i)=>{let c=i;for(let j=0;j<8;j++)c=c&1?0xedb88320^(c>>>1):c>>>1;return c>>>0});
   function chunk(type,data){const bytes=join([Array.from(type,c=>c.charCodeAt(0)),data]);let crc=0xffffffff;for(let x of bytes)crc=table[(crc^x)&255]^(crc>>>8);return join([u32(data.length),bytes,u32((crc^0xffffffff)>>>0)])}
   const scan=new Uint8Array((N+1)*N);for(let y=0;y<N;y++)scan.set(pixels.subarray(y*N,(y+1)*N),y*(N+1)+1);
   const blocks=[[0x78,0x01]];let a=1,b=0;for(const x of scan){a=(a+x)%65521;b=(b+a)%65521}for(let p=0;p<scan.length;){const n=Math.min(65535,scan.length-p);blocks.push([p+n===scan.length?1:0,n&255,n>>>8,(~n)&255,((~n)>>>8)&255],scan.subarray(p,p+n));p+=n}blocks.push(u32((b<<16)|a));
   return join([[137,80,78,71,13,10,26,10],chunk("IHDR",[...u32(N),...u32(N),8,3,0,0,0]),chunk("PLTE",palette.flat()),chunk("IDAT",join(blocks)),chunk("IEND",[])]);
 }
 function paletteFor(lo,hi,shift){let pal=[];for(let h=0;h<16;h++)for(let v=0;v<16;v++){let t=v/15, k=(h-7.5)/7.5;pal.push(lo.map((l,i)=>Math.round(clip(mix(l,hi[i],t)+shift[i]*k,0,255))))}return pal}
 const normalPalette=[];for(let y=0;y<16;y++)for(let x=0;x<16;x++){let nx=(x-7.5)/7.5*.85,ny=(y-7.5)/7.5*.85;let z=1;let l=Math.hypot(nx,ny,z);normalPalette.push([nx/l,ny/l,z/l].map(v=>Math.round((v*.5+.5)*255)))}
 function material(name,lo,hi,shift,field,normalScale){
   let c=new Uint8Array(N*N),height=new Float32Array(N*N);
   for(let y=0;y<N;y++)for(let x=0;x<N;x++){let i=y*N+x,[v,h,z]=field(x,y);c[i]=(Math.round(clip(h)*15)<<4)|Math.round(clip(v)*15);height[i]=z}
   let n=new Uint8Array(N*N);const at=(x,y)=>height[((y+N)%N)*N+(x+N)%N];
   for(let y=0;y<N;y++)for(let x=0;x<N;x++){const dx=clip((at(x-1,y)-at(x+1,y))*normalScale,-.85,.85),dy=clip((at(x,y+1)-at(x,y-1))*normalScale,-.85,.85);n[y*N+x]=(Math.round((dy/.85+1)*7.5)<<4)|Math.round((dx/.85+1)*7.5)}
   return {[name+"-color.png"]:pngIndexed(c,paletteFor(lo,hi,shift)),[name+"-normal.png"]:pngIndexed(n,normalPalette)};
 }
 function boards(x,y,worn){
   const row=Math.floor(y/128),f=y%128,edge=Math.min(f,127-f);
   const grain=noise(x,y,5,111,42),long=noise(x,y,3,38,57),warp=noise(x,y,8,7,59);
   const line=Math.sin((y+4*warp+1.4*Math.sin(x/N*TAU*2))*TAU/12);
   const seam=sm(clip(edge/4)),bevel=sm(clip(edge/11));
   let knot=0,ring=0;
   for(let j=0;j<2;j++){const kx=(89+row*173+j*243)%N,ky=24+((row*43+j*61)%78),dx=Math.min(Math.abs(x-kx),N-Math.abs(x-kx))/37,dy=(f-ky)/11;let r=Math.hypot(dx,dy);if(r<1.6){knot+=Math.exp(-r*r*5);ring+=Math.sin(r*TAU*2)*Math.exp(-r*r*1.6)}}
   const cracks=(noise(x,y,6,95,93)>.83?1:0)*noise(x,y,3,8,12),rot=noise(x,y,7,9,119),weather=noise(x,y,4,4,23);
   const shade=.48+(hash(row,0,43)-.5)*.24+(grain-.5)*.30+(long-.5)*.23+(warp-.5)*.12+line*.035-knot*.25+ring*.045-cracks*.10+(bevel-1)*.18+(seam-1)*.30;
   const val=shade+(worn?-.11+(rot-.5)*.17:0);
   const depth=.64*bevel+.30*seam+(grain-.5)*.09+(long-.5)*.08-knot*.09+ring*.018-cracks*.035;
   return [val,.38+(weather-.5)*.55+(worn?.13:0),depth];
 }
 const out={...material("wall",[40,32,25],[150,126,91],[10,8,3],(x,y)=>boards(x,y,false),1.85),
 ...material("plaster",[34,31,25],[127,115,87],[8,9,4],(x,y)=>boards(x,y,true),1.85),
 ...material("foliage",[24,33,19],[121,139,65],[9,9,5],(x,y)=>{const a=noise(x,y,12,12,43),b=noise(x,y,46,46,42);return[.19+a*.60+b*.12,.25+noise(x,y,7,9,81)*.64,.5+(a-.5)*.04]},.5),
 ...material("cloth",[38,37,29],[166,160,132],[6,5,2],(x,y)=>{const a=noise(x,y,14,9,11),b=noise(x,y,38,37,31),weave=((x%4===0?1:0)+(y%4===0?1:0))*.022;return[.25+a*.38+b*.19+weave,.4+noise(x,y,5,7,83)*.22,.5+(a-.5)*.07+weave]},1.0),
 ...material("housing",[67,35,22],[227,148,65],[12,7,2],(x,y)=>{const a=noise(x,y,12,10,43),b=noise(x,y,90,90,82),wear=noise(x,y,27,19,23);return[.46+a*.40-(wear>.76?.32:0)+(b-.5)*.10,.4+(a-.5)*.4,.5+(b-.5)*.04-(wear>.76?.03:0)]},.9),
 ...material("metal",[38,41,38],[182,183,165],[3,4,5],(x,y)=>{const a=noise(x,y,7,28,12),b=noise(x,y,4,128,63),c=noise(x,y,17,13,71);return[.42+a*.30+(b-.5)*.18+(c-.5)*.12,.50+(c-.5)*.5,.5+(b-.5)*.035]},.9),
 ...material("skin",[119,82,57],[228,186,142],[5,4,3],(x,y)=>{let a=noise(x,y,12,12,43),b=noise(x,y,50,50,82);return[.52+a*.22+(b-.5)*.06,.45+(a-.5)*.4,.5+(b-.5)*.015]},.4)};
 return out;
}
const output = process.argv[2];
if (!output) throw Error('Provide the existing material output directory');
for (const [name, bytes] of Object.entries(authorSurfaces())) writeFileSync(resolve(output, name), bytes);
