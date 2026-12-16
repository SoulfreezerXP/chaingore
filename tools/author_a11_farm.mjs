// Deterministic original A11 farm surfaces. Run explicitly, not from CI.
import { writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
function authorFarmMaterials(){
 const W=512,TAU=2*Math.PI;
 const clamp=(v,l=0,h=1)=>Math.max(l,Math.min(h,v)),mix=(a,b,t)=>a+(b-a)*t,smooth=t=>t*t*(3-2*t);
 function hash(x,y,s){let a=(Math.imul(x+7937,374761393)+Math.imul(y+1947,668265263)+Math.imul(s,1274126177))|0;a=Math.imul(a^(a>>>13),1274126177);return((a^(a>>>16))>>>0)/4294967295}
 function noise(x,y,nx,ny,s,H){let u=x/W*nx,v=y/H*ny,ix=Math.floor(u),iy=Math.floor(v),fx=smooth(u-ix),fy=smooth(v-iy);const at=(a,b)=>hash(((a%nx)+nx)%nx,((b%ny)+ny)%ny,s);return mix(mix(at(ix,iy),at(ix+1,iy),fx),mix(at(ix,iy+1),at(ix+1,iy+1),fx),fy)}
 function pngIndexed(pixels,palette,H){
   const u32=n=>[(n>>>24)&255,(n>>>16)&255,(n>>>8)&255,n&255],join=arrays=>{let out=new Uint8Array(arrays.reduce((s,a)=>s+a.length,0)),o=0;for(let a of arrays){out.set(a,o);o+=a.length}return out};
   const table=Array.from({length:256},(_,i)=>{let c=i;for(let j=0;j<8;j++)c=c&1?0xedb88320^(c>>>1):c>>>1;return c>>>0});
   function chunk(type,data){const bytes=join([Array.from(type,c=>c.charCodeAt(0)),data]);let crc=0xffffffff;for(let x of bytes)crc=table[(crc^x)&255]^(crc>>>8);return join([u32(data.length),bytes,u32((crc^0xffffffff)>>>0)])}
   const scan=new Uint8Array((W+1)*H);for(let y=0;y<H;y++)scan.set(pixels.subarray(y*W,(y+1)*W),y*(W+1)+1);
   const blocks=[[0x78,0x01]];let a=1,b=0;for(const x of scan){a=(a+x)%65521;b=(b+a)%65521}for(let p=0;p<scan.length;){const n=Math.min(65535,scan.length-p);blocks.push([p+n===scan.length?1:0,n&255,n>>>8,(~n)&255,((~n)>>>8)&255],scan.subarray(p,p+n));p+=n}blocks.push(u32((b<<16)|a));
   return join([[137,80,78,71,13,10,26,10],chunk("IHDR",[...u32(W),...u32(H),8,3,0,0,0]),chunk("PLTE",palette.flat()),chunk("IDAT",join(blocks)),chunk("IEND",[])]);
 }
 function palette(a,b){const p=[];for(let h=0;h<16;h++)for(let v=0;v<16;v++){const t=v/15,k=h/15;const low=mix(.43,1.35,t);p.push(a.map((x,i)=>Math.round(clamp(mix(x,b[i],k)*low,0,255))))}return p}
 const np=[];for(let y=0;y<16;y++)for(let x=0;x<16;x++){const nx=(x-7.5)/7.5*.85,ny=(y-7.5)/7.5*.85,l=Math.hypot(nx,ny,1);np.push([nx/l,ny/l,1/l].map(v=>Math.round((v*.5+.5)*255)))}
 function material(name,H,colors,field,strength,repeat){
   let c=new Uint8Array(W*H),h=new Float32Array(W*H);
   for(let y=0;y<H;y++)for(let x=0;x<W;x++){let i=y*W+x,[v,k,z]=field(x,y);c[i]=(Math.round(clamp(k)*15)<<4)|Math.round(clamp(v)*15);h[i]=z}
   let n=new Uint8Array(W*H);const at=(x,y)=>h[(repeat?(y+H)%H:clamp(y,0,H-1))*W+(repeat?(x+W)%W:clamp(x,0,W-1))];
   for(let y=0;y<H;y++)for(let x=0;x<W;x++){const dx=clamp((at(x-1,y)-at(x+1,y))*strength,-.85,.85),dy=clamp((at(x,y+1)-at(x,y-1))*strength,-.85,.85);n[y*W+x]=(Math.round((dy/.85+1)*7.5)<<4)|Math.round((dx/.85+1)*7.5)}
   return {[name+"-color.png"]:pngIndexed(c,palette(...colors),H),[name+"-normal.png"]:pngIndexed(n,np,H)};
 }
 function roof(x,y,s){
   const H=268, panel=Math.floor(x/64),course=Math.min(2,Math.floor(y/90));
   // Forty-eight narrow ribs across the 12.7 m roof; eight metal sheets,
   // three horizontal courses. Relief and weathering are separate fields.
   const rib=(1+Math.cos(TAU*x/W*48))*.5;
   const crease=Math.pow(rib,2.1);
   const broad=noise(x,y,13,8,s,H),medium=noise(x,y,31,25,s+11,H),fine=noise(x,y,128,100,s+15,H);
   const runoff=noise(x,y,81,4,s+31,H);
   const corrosion=clamp((broad*.56+medium*.25+runoff*.19-.38)*2.65);
   const sideEdge=Math.min(x%64,63-x%64),lap=Math.min(y%90,89-y%90);
   const seam=(sideEdge<2?.13:0)+(lap<2?.19:0);
   const screw=(sideEdge<4&&(Math.abs(y%45-6)<1.6))?1:0;
   const v=.57+(hash(panel,course,s+1)-.5)*.24+(fine-.5)*.12+(medium-.5)*.12+(runoff-.5)*.08-seam-screw*.16-corrosion*.12;
   return [v,corrosion,.12+.53*crease+(lap<3?.18:0)+(sideEdge<2?.07:0)+screw*.08-(fine-.5)*corrosion*.035];
 }
 function masonry(x,y){
   const H=512,rows=4,step=H/rows,row=Math.floor(y/step),shift=row%2?W/6:0,xx=(x+shift)%W;
   const col=Math.floor(xx/(W/3)),fx=xx%(W/3),fy=y%step;
   const warp=noise(x,y,11,11,903,H),edge=Math.min(fx,W/3-fx,fy,step-fy)+(warp-.5)*14;
   const relief=smooth(clamp((edge-1)/12)),stone=hash(col,row,904),coarse=noise(x,y,22,22,905,H),fine=noise(x,y,94,94,906,H);
   return [.30+relief*(.19+stone*.30)+(coarse-.5)*.14+(fine-.5)*.08,.24+stone*.40,.12+.65*relief+(coarse-.5)*.12*relief+(fine-.5)*.04];
 }
 return {...material("roof-large-front",268,[[115,128,133],[111,54,33]],(x,y)=>roof(x,y,1401),1.25,false),
 ...material("roof-large-back",268,[[104,119,127],[107,53,31]],(x,y)=>roof(x,y,1513),1.25,false),
 ...material("masonry",512,[[116,119,111],[131,103,77]],masonry,1.15,true)};
}
const output = process.argv[2];
if (!output) throw Error('Provide the existing material output directory');
for (const [name, bytes] of Object.entries(authorFarmMaterials())) writeFileSync(resolve(output, name), bytes);
