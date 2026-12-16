import assert from 'node:assert/strict';
import { chromium } from 'playwright';
import { PNG } from 'pngjs';
const browser=await chromium.launch({headless:true,args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
try {
  const page=await browser.newPage({viewport:{width:1100,height:840}});
  const errors=[];
  page.on('pageerror',e=>{errors.push(String(e));console.error('Browser page error:',e);});
  page.on('console',m=>{if(m.type()==='error'){errors.push(m.text());console.error('Browser console error:',m.text());}});
  page.on('requestfailed',request=>console.error('Browser request failed:',request.url(),request.failure()?.errorText));
  await page.goto('http://127.0.0.1:8765/index.html');
  await page.waitForFunction(()=>window.isoState, undefined, {timeout:30000});
  const first=await page.evaluate(()=>window.isoState);
  const shot=PNG.sync.read(await page.locator('#canvas').screenshot());
  let lit=0;
  for(let i=0;i<shot.data.length;i+=4) if(shot.data[i]+shot.data[i+1]+shot.data[i+2]>120)lit++;
  assert(lit>shot.width*shot.height*.05,'Scene is blank or almost black');
  // A5 diagnostic: a real alpha-textured magenta mark must appear, disappear,
  // and reappear with the A5-only toggle. No lighting or camera changes.
  const magentaPixels=image=>{
    let count=0;
    for(let i=0;i<image.data.length;i+=4) {
      const r=image.data[i],g=image.data[i+1],b=image.data[i+2];
      if(r>160&&b>135&&g<100&&r>g*1.6&&b>g*1.6)count++;
    }
    return count;
  };
  const waitForProbe=async(predicate,label)=>{
    let count=0;
    for(let i=0;i<20;i++) {
      count=magentaPixels(PNG.sync.read(await page.locator('#canvas').screenshot()));
      if(predicate(count))return count;
      await page.waitForTimeout(100);
    }
    assert(predicate(count),label+' (magenta pixels: '+count+')');
    return count;
  };
  const probeOn=await waitForProbe(n=>n>300,'A5 probe is not visible');
  await page.keyboard.press('v');
  const probeOff=await waitForProbe(n=>n<probeOn*.15,'A5 probe did not disappear');
  await page.keyboard.press('v');
  const probeAgain=await waitForProbe(n=>n>probeOn*.7,'A5 probe did not reappear');
  console.log('A5 decal probe pixels: on='+probeOn+', off='+probeOff+', on='+probeAgain);
  // The fixed 4:3 render surface must remain undistorted in fullscreen.
  await page.setViewportSize({width:1280,height:720});
  await page.keyboard.press('F4');
  await page.waitForFunction(()=>document.fullscreenElement===document.documentElement);
  await page.waitForFunction(()=>document.getElementById('fullscreen').getAttribute('aria-pressed')==='true');
  const fullscreen=await page.evaluate(()=>{
    const canvas=document.getElementById('canvas');
    const rect=canvas.getBoundingClientRect();
    return {width:canvas.width,height:canvas.height,cssWidth:rect.width,cssHeight:rect.height,
      viewportWidth:innerWidth,viewportHeight:innerHeight};
  });
  assert.equal(fullscreen.width,1024);
  assert.equal(fullscreen.height,768);
  assert(Math.abs(fullscreen.cssWidth/fullscreen.cssHeight-4/3)<.02,'Fullscreen must preserve the camera aspect ratio');
  assert(fullscreen.cssWidth<=fullscreen.viewportWidth+1&&fullscreen.cssHeight<=fullscreen.viewportHeight+1,'Fullscreen canvas must fit the viewport');
  const fullscreenShot=PNG.sync.read(await page.locator('#canvas').screenshot());
  let fullscreenLit=0;
  for(let i=0;i<fullscreenShot.data.length;i+=4) if(fullscreenShot.data[i]+fullscreenShot.data[i+1]+fullscreenShot.data[i+2]>120)fullscreenLit++;
  assert(fullscreenLit>fullscreenShot.width*fullscreenShot.height*.05,'Fullscreen scene is blank or almost black');
  await page.keyboard.press('F4');
  await page.waitForFunction(()=>document.fullscreenElement===null);
  await page.waitForFunction(()=>document.getElementById('fullscreen').getAttribute('aria-pressed')==='false');
  assert.equal(await page.locator('#fullscreen-error').textContent(),'');
  await page.setViewportSize({width:1100,height:840});
  await page.keyboard.down('Space');
  await page.waitForFunction(()=>window.isoState.destroyed>0);
  await page.waitForFunction(()=>window.isoState.remaining<55);
  await page.waitForTimeout(1000);
  assert.equal(await page.evaluate(()=>window.isoState.active),1,'Holding Space must keep the saw active');
  assert.equal(await page.evaluate(()=>window.isoState.attacks),1,'Holding Space must not retrigger');
  await page.keyboard.up('Space');
  // Project world positions onto the fixed ISO camera's ground-plane axes.
  const state=()=>page.evaluate(()=>window.isoState);
  const screenX=s=>s.x+s.y;
  const screenY=s=>s.y-s.x;
  await page.keyboard.down('ArrowLeft');
  await page.waitForFunction(({x,y})=>window.isoState.x+window.isoState.y<x+y-.6,first);
  await page.keyboard.up('ArrowLeft');
  const left=await state();
  assert(Math.abs(screenY(left)-screenY(first))<.001,'Screen-left movement must not drift vertically in free space');
  // Opposite keys: newest wins, releasing it restores the older held key.
  await page.keyboard.down('ArrowLeft');
  const leftStart=screenX(await state());
  await page.waitForFunction(x=>window.isoState.x+window.isoState.y<x-.5,leftStart);
  await page.keyboard.down('ArrowRight');
  const rightStart=screenX(await state());
  await page.waitForFunction(x=>window.isoState.x+window.isoState.y>x+.5,rightStart);
  await page.keyboard.up('ArrowRight');
  const fallback=screenX(await state());
  await page.waitForFunction(x=>window.isoState.x+window.isoState.y<x-.5,fallback);
  await page.keyboard.up('ArrowLeft');
  await page.keyboard.down('ArrowRight');
  await page.keyboard.down('ArrowLeft');
  const reverse=screenX(await state());
  await page.waitForFunction(x=>window.isoState.x+window.isoState.y<x-.5,reverse);
  await page.keyboard.up('ArrowLeft');
  const reverseFallback=screenX(await state());
  await page.waitForFunction(x=>window.isoState.x+window.isoState.y>x+.5,reverseFallback);
  await page.keyboard.up('ArrowRight');
  await page.keyboard.down('ArrowUp');
  await page.keyboard.down('ArrowLeft');
  const diagonal=await state();
  await page.waitForFunction(({x,y})=>window.isoState.x+window.isoState.y<x+y-.35&&window.isoState.y-window.isoState.x>y-x+.35,diagonal);
  await page.keyboard.down('ArrowDown');
  const opposite=await state();
  await page.waitForFunction(({x,y})=>window.isoState.x+window.isoState.y<x+y-.35&&window.isoState.y-window.isoState.x<y-x-.35,opposite);
  await page.keyboard.up('ArrowDown');
  const verticalFallback=await state();
  await page.waitForFunction(({x,y})=>window.isoState.x+window.isoState.y<x+y-.35&&window.isoState.y-window.isoState.x>y-x+.35,verticalFallback);
  await page.keyboard.up('ArrowLeft');
  await page.keyboard.up('ArrowUp');
  await page.waitForFunction(()=>window.isoPerf);
  await page.keyboard.down('e');
  await page.waitForTimeout(250);
  await page.keyboard.up('e');
  await page.waitForFunction(()=>window.isoState.length>2.2);
  await page.keyboard.press('b');
  await page.waitForFunction(()=>window.isoState.particles>1000);
  assert.equal((await page.request.get('http://127.0.0.1:8765/music.mp3')).status(),200);
  assert.deepEqual(errors,[]);
  console.log('ISO browser smoke, rendered pixels, fullscreen aspect ratio and rendering, wall cutting, movement, saw upgrade and particle burst passed.');
} finally {await browser.close();}
