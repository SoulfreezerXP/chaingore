import assert from 'node:assert/strict';
import { chromium } from 'playwright';
import { PNG } from 'pngjs';
import { mkdirSync, writeFileSync } from 'node:fs';
// Visual review files are optional; the actual render assertions below remain mandatory.
async function saveVisual(name, save) {
  try {
    mkdirSync('screenshots',{recursive:true});
    await save('screenshots/'+name);
  } catch (error) {
    console.warn('Optional visual capture failed:',name,String(error));
  }
}
const browser=await chromium.launch({headless:true,args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
try {
  const page=await browser.newPage({viewport:{width:1100,height:840}});
  const errors=[];
  const loadedModels=[];
  page.on('console',m=>{
    if(m.text().includes('GLB loaded:'))loadedModels.push(m.text());
    if(m.text().startsWith('[startup] ')||m.text().startsWith('GPU uploads:'))console.log(m.text());
  });
  page.on('pageerror',e=>{errors.push(String(e));console.error('Browser page error:',e);});
  page.on('console',m=>{if(m.type()==='error'){errors.push(m.text());console.error('Browser console error:',m.text());}});
  page.on('requestfailed',request=>console.error('Browser request failed:',request.url(),request.failure()?.errorText));
  await page.goto('http://127.0.0.1:8765/index.html');
  await page.waitForFunction(()=>window.isoState, undefined, {timeout:30000});
  const startupReport=await page.evaluate(()=>localStorage.getItem('tcm-startup-report'));
  console.log('Startup checkpoints:\n'+startupReport);
  assert(startupReport?.includes('First renderer call returned'),'First renderer checkpoint missing');
  assert(await page.locator('#touch-controls').isHidden(),'Touch controls must be hidden on desktop');
  assert(loadedModels.some(s=>s.includes('tree.glb (2 primitives)')),'Tree GLB must load both material parts');
  assert(loadedModels.some(s=>s.includes('stool.glb (1 primitives)')),'Stool GLB must load');
  for (const name of ['player','chainsaw']) {
    assert(loadedModels.some(s=>s.includes('/assets/models/'+(name==='player'?'imported-player':'imported-saw')+'/'+name+'.glb (1 primitives)')),name+' prepared GLB must load');
  }
  for (const [name,count] of [['couch',5],['bed',3],['cabinet',3],['table',2],['shrub',2],['grass',1]]) {
    assert(loadedModels.some(s=>s.includes(name+'.glb ('+count+' primitives)')),name+' GLB must load all material parts');
  }
  for (const [name,count] of [["actor-torso",2],["actor-head",2],["actor-leg",1],["actor-boot",2],["actor-arm",1],["actor-forearm",1],["actor-hand",1],["enemy-head",1],["saw-housing",2],["saw-blade",1],["saw-tip",1],["saw-tooth",1]]) {
    assert(loadedModels.some(s=>s.includes(name+'.glb ('+count+' primitives)')),name+' GLB must load all material parts');
  }
  for (const name of ['table-fragment-top',...Array.from({length:4},(_,i)=>'table-fragment-leg'+i),
    ...[4,1,2,2,2].flatMap((n,p)=>Array.from({length:n},(_,i)=>'couch-fragment-'+p+'-'+i))]) {
    assert(loadedModels.some(s=>s.includes(name+'.glb (')),name+' must load');
  }
  for (const [name,counts] of [['bed',[7,1,2]],['cabinet',[4,2,2]],['stool',[7]]]) {
    for (let p=0;p<counts.length;p++) for(let i=0;i<counts[p];i++) {
      const file=name+'-fragment-'+p+'-'+i+'.glb';
      assert(loadedModels.some(s=>s.includes(file+' (')),file+' must load');
    }
  }
  await page.waitForFunction(()=>window.isoEffects&&window.isoEffects.emitters>=2&&window.isoEffects.lights>4);
  await page.waitForFunction(()=>window.isoEffects.lamps===7&&window.isoEffects.enemyLights===4);
  await page.waitForFunction(()=>window.isoCollision);
  await page.keyboard.press('k');
  await page.waitForFunction(()=>window.isoCollision.visible===1);
  await page.keyboard.press('k');
  await page.waitForFunction(()=>window.isoCollision.visible===0);
  const first=await page.evaluate(()=>window.isoState);
  const world=await page.evaluate(()=>window.isoWorld);
  assert(world.total>400&&world.active>0&&world.active<55&&world.visible>0&&world.visible<world.total/2);
  assert(Math.abs(world.x-first.x)<.001&&Math.abs(world.y-first.y)<.001);
  console.log('A10 initial view',world);
  // Short, observational sample of steady-state WebGL submission. This is
  // test-only instrumentation, not a release-build profiling dependency.
  const submissionProfile=await page.evaluate(async()=>{
    const proto=WebGL2RenderingContext.prototype;
    const methods=['drawArraysInstanced','drawElementsInstanced','bindTexture',
      'bindBufferBase','bufferData','bufferSubData','texSubImage2D','texSubImage3D','generateMipmap'];
    const originals=new Map();
    const counts={draws:0,instances:0,arrayTextureBinds:0,uniformBufferBinds:0,
      uniformWrites:0,instanceWrites:0,materialTableUploads:0,textureUploads:0,mipmaps:0};
    for(const name of methods) {
      const original=proto[name];
      originals.set(name,original);
      proto[name]=function(...args) {
        switch(name) {
          case 'drawArraysInstanced': counts.draws++;counts.instances+=args[3];break;
          case 'drawElementsInstanced': counts.draws++;counts.instances+=args[4];break;
          case 'bindTexture': if(args[0]===this.TEXTURE_2D_ARRAY)counts.arrayTextureBinds++;break;
          case 'bindBufferBase': if(args[0]===this.UNIFORM_BUFFER)counts.uniformBufferBinds++;break;
          case 'bufferData':
          case 'bufferSubData':
            if(args[0]===this.UNIFORM_BUFFER)counts.uniformWrites++;
            if(args[0]===this.ARRAY_BUFFER)counts.instanceWrites++;
            break;
          case 'texSubImage2D':counts.materialTableUploads++;break;
          case 'texSubImage3D':counts.textureUploads++;break;
          case 'generateMipmap':counts.mipmaps++;break;
        }
        return Reflect.apply(original,this,args);
      };
    }
    const frames=8;
    const nextFrame=()=>new Promise(resolve=>requestAnimationFrame(resolve));
    const start=performance.now();
    try {
      for(let i=0;i<frames;i++)await nextFrame();
      return {frames,elapsedMs:performance.now()-start,counts,
        perFrame:Object.fromEntries(Object.entries(counts).map(([k,v])=>[k,v/frames]))};
    } finally {
      for(const [name,original] of originals)proto[name]=original;
    }
  });
  console.log('Renderer submission profile (Chromium SwiftShader): '+JSON.stringify(submissionProfile));
  // Capture the canvas region directly: locator.screenshot waits for consecutive
  // stable animation frames, which can stall under software WebGL rendering.
  const capture=async()=>{
    const bounds=await page.locator('#canvas').boundingBox({timeout:30000});
    assert(bounds&&bounds.width>0&&bounds.height>0,'Canvas must have visible bounds');
    return PNG.sync.read(await page.screenshot({clip:bounds,timeout:60000}));
  };
  const shot=await capture();
  let lit=0;
  for(let i=0;i<shot.data.length;i+=4) if(shot.data[i]+shot.data[i+1]+shot.data[i+2]>120)lit++;
  assert(lit>shot.width*shot.height*.05,'Scene is blank or almost black');
  // A6: compare the same view with normal mapping enabled and disabled.
  const difference=(a,b)=>{
    let count=0;
    for(let i=0;i<a.data.length;i+=4) {
      if(Math.abs(a.data[i]-b.data[i])+Math.abs(a.data[i+1]-b.data[i+1])+Math.abs(a.data[i+2]-b.data[i+2])>30)count++;
    }
    return count;
  };
  console.log('Initial scene rendered; capturing normal-map comparison.');
  const normalOn=await capture();
  await page.keyboard.press('n');
  await page.waitForTimeout(300);
  const normalOff=await capture();
  await page.keyboard.press('n');
  await page.waitForTimeout(300);
  const normalAgain=await capture();
  const changed=difference(normalOn,normalOff);
  const restored=difference(normalOff,normalAgain);
  assert(changed>1000&&restored>1000,'Normal toggle must visibly affect the rendered scene');
  console.log('A6 normal comparison pixels: '+changed+' / '+restored);
  await page.keyboard.press('v');
  await page.keyboard.press('v');
  // Fullscreen fills the monitor; drawing buffer and projection share its aspect.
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
  assert(Math.abs(fullscreen.cssWidth-fullscreen.viewportWidth)<=1&&Math.abs(fullscreen.cssHeight-fullscreen.viewportHeight)<=1,'Fullscreen must fill both viewport dimensions');
  assert(Math.abs(fullscreen.width/fullscreen.height-fullscreen.cssWidth/fullscreen.cssHeight)<.004,'Drawing buffer must match display aspect');
  assert(fullscreen.height<=768,'Keep the vertical render budget');
  const fullscreenShot=await capture();
  await saveVisual('fullscreen-farm.png',path=>writeFileSync(path,PNG.sync.write(fullscreenShot)));
  let fullscreenLit=0;
  for(let i=0;i<fullscreenShot.data.length;i+=4) if(fullscreenShot.data[i]+fullscreenShot.data[i+1]+fullscreenShot.data[i+2]>120)fullscreenLit++;
  assert(fullscreenLit>fullscreenShot.width*fullscreenShot.height*.05,'Fullscreen scene is blank or almost black');
  await page.keyboard.press('F4');
  await page.waitForFunction(()=>document.fullscreenElement===null);
  await page.waitForFunction(()=>document.getElementById('fullscreen').getAttribute('aria-pressed')==='false');
  await page.waitForFunction(()=>document.getElementById('canvas').width===1024&&document.getElementById('canvas').height===768);
  assert.equal(await page.locator('#fullscreen-error').textContent(),'');
  await page.setViewportSize({width:1100,height:840});
  await page.keyboard.down('Space');
  await page.waitForFunction(()=>window.isoState.destroyed>0);
  await saveVisual('saw-action.jpg',path=>page.screenshot({path,type:'jpeg',quality:90,timeout:15000}));
  await page.waitForFunction(()=>window.isoState.remaining<55);
  await page.waitForFunction(()=>window.isoEffects.enemyLights===3);
  await page.waitForFunction(()=>window.isoEffects.lamps===6);
  await page.waitForTimeout(1000);
  assert.equal(await page.evaluate(()=>window.isoState.active),1,'Holding Space must keep the saw active');
  assert.equal(await page.evaluate(()=>window.isoState.attacks),1,'Holding Space must not retrigger');
  await page.keyboard.up('Space');
  await page.waitForFunction(()=>window.isoEffects.decals>0);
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
  const stressStart=await page.evaluate(()=>window.isoPerf);
  const stressSample=await page.waitForFunction(previous=>{
    const current=window.isoPerf;
    return current&&JSON.stringify(current)!==JSON.stringify(previous)&&window.isoEffects.particles>0
      ? current : false;
  },stressStart);
  console.log('A9 performance (1024x768, Chromium SwiftShader, particle burst): '+JSON.stringify(await stressSample.jsonValue()));
  assert.equal((await page.request.get('http://127.0.0.1:8765/music.mp3')).status(),200);
  // Drive the real player to the nearest bed with normal movement controls.
  await page.keyboard.press('r');
  await page.waitForFunction(()=>window.isoState.destroyed===0&&window.isoEffects.furniture===0&&
    window.isoEffects.lamps===7&&window.isoEffects.enemyLights===4);
  await page.keyboard.down('Space');
  await page.keyboard.down('ArrowDown');
  await page.waitForFunction(()=>window.isoState.y<-2.6,undefined,{timeout:30000});
  await page.keyboard.down('ArrowRight');
  await page.waitForFunction(()=>window.isoEffects.furniture>0,undefined,{timeout:30000});
  await page.keyboard.up('ArrowRight');
  await page.keyboard.up('ArrowDown');
  await page.keyboard.up('Space');
  await saveVisual('interior.jpg',path=>page.screenshot({path,type:'jpeg',quality:90,timeout:15000}));
  assert.deepEqual(errors,[]);
  console.log('ISO desktop browser regression passed.');
  await page.close();
  // Actual Chromium touch events on a phone-like landscape viewport.
  const mobile = await browser.newPage({viewport:{width:720,height:405},
    isMobile:true,hasTouch:true,deviceScaleFactor:1,
    userAgent:'Mozilla/5.0 (Linux; Android 13; Mobile) AppleWebKit/537.36 Chrome/130.0.0.0 Mobile Safari/537.36'});
  const mobileErrors=[];
  mobile.on('pageerror',e=>mobileErrors.push(String(e)));
  await mobile.goto('http://127.0.0.1:8765/index.html');
  await mobile.waitForFunction(()=>window.isoState,undefined,{timeout:60000});
  assert(await mobile.locator('#touch-controls').isVisible(),'Mobile must show touch controls');
  const mobileStart=await mobile.evaluate(()=>window.isoState);
  const cdp=await mobile.context().newCDPSession(mobile);
  const stick=await mobile.locator('#touch-stick').boundingBox();
  assert(stick);
  const point={x:stick.x+stick.width*.16,y:stick.y+stick.height*.5};
  await cdp.send('Input.dispatchTouchEvent',{type:'touchStart',touchPoints:[point]});
  await mobile.waitForFunction(({x,y})=>window.isoState.x+window.isoState.y<x+y-.5,mobileStart,{timeout:60000});
  await cdp.send('Input.dispatchTouchEvent',{type:'touchEnd',touchPoints:[]});
  const stopped=await mobile.evaluate(()=>window.isoState);
  await mobile.waitForTimeout(500);
  const afterRelease=await mobile.evaluate(()=>window.isoState);
  // A slow software frame may process the final already queued tick.
  assert(Math.abs(afterRelease.x+afterRelease.y-stopped.x-stopped.y)<1.6,'Release must stop mobile movement');
  const saw=await mobile.locator('#touch-saw').boundingBox();
  assert(saw);
  const before=await mobile.evaluate(()=>window.isoState.attacks);
  await cdp.send('Input.dispatchTouchEvent',{type:'touchStart',touchPoints:[{x:saw.x+saw.width/2,y:saw.y+saw.height/2}]});
  await mobile.waitForFunction(n=>window.isoState.attacks>n,before,{timeout:60000});
  await cdp.send('Input.dispatchTouchEvent',{type:'touchEnd',touchPoints:[]});
  await mobile.waitForFunction(()=>document.getElementById('touch-saw').dataset.active==='false');
  await saveVisual('mobile-controls.jpg',path=>mobile.screenshot({path,type:'jpeg',quality:90,timeout:15000}));
  assert.deepEqual(mobileErrors,[]);
  console.log('Mobile joystick, saw touch events and desktop hiding passed.');
} finally {await browser.close();}
