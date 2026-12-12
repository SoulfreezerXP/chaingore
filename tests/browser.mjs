import assert from "node:assert/strict";
import {createServer} from "node:http";
import {readFile} from "node:fs/promises";
import {chromium} from "playwright";
const html=await readFile(new URL("../build/index.html",import.meta.url));
const server=createServer((req,res)=>{res.writeHead(200,{"Content-Type":"text/html; charset=utf-8"});res.end(html);});
await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
let browser;
try{
 browser=await chromium.launch({headless:true,args:["--use-gl=angle","--use-angle=swiftshader","--enable-unsafe-swiftshader"]});
 const page=await browser.newPage({viewport:{width:960,height:680}});
 await page.addInitScript(()=>{
  window.motorGainTargets=[];
  let motorMaster;
  const createGain=BaseAudioContext.prototype.createGain;
  BaseAudioContext.prototype.createGain=function(...args){
   const node=createGain.apply(this,args);if(!motorMaster)motorMaster=node.gain;return node;
  };
  const original=AudioParam.prototype.setTargetAtTime;
  AudioParam.prototype.setTargetAtTime=function(value,...args){
   if(this===motorMaster)window.motorGainTargets.push(value);
   return original.call(this,value,...args);
  };
 });
 const errors=[];page.on("pageerror",e=>errors.push(e.message));page.on("console",m=>{if(m.type()==="error")errors.push(m.text());});
 const url="http://127.0.0.1:"+server.address().port;
 await page.goto(url);await page.waitForFunction(()=>window.experiment);
 assert.match(await page.locator("#backend").textContent(),/WebAssembly \/ WebGL 2/);
 await page.waitForFunction(()=>/\b[1-9]\d* FPS\b/.test(document.querySelector("#status").textContent));
 const buildLine=(await page.locator("#status").textContent()).split("\n")[0];
 assert.match(buildLine,/^Build (\d+\.\d+|local-\d+)$/);
 if(process.env.GITHUB_RUN_NUMBER)
   assert.equal(buildLine,"Build "+process.env.GITHUB_RUN_NUMBER+"."+(process.env.GITHUB_RUN_ATTEMPT||"1"));
 assert.equal(await page.evaluate(()=>window.experiment.saw_enabled()),1);
 assert.equal(await page.evaluate(()=>window.experiment.remaining()),55);
 await page.waitForFunction(()=>document.querySelector('#remaining').textContent==='55 / 55 LEFT');
 assert.ok(await page.evaluate(()=>window.experiment.light_count()>0));
 assert.equal(await page.evaluate(()=>window.experiment.texture_layers()),5);
 assert.equal(await page.evaluate(()=>document.querySelector('#game').getContext('webgl2').getTexParameter(document.querySelector('#game').getContext('webgl2').TEXTURE_2D_ARRAY,document.querySelector('#game').getContext('webgl2').TEXTURE_IMMUTABLE_FORMAT)),true);
 assert.equal(await page.locator("#sound").isVisible(),true);
 const assertLayout=async(target)=>{
  const layout=await target.evaluate(()=>{
   const bounds=id=>{const r=document.querySelector(id).getBoundingClientRect();return {x:r.x,y:r.y,right:r.right,bottom:r.bottom,width:r.width,height:r.height};};
   return {w:innerWidth,h:innerHeight,scrollW:document.documentElement.scrollWidth,scrollH:document.documentElement.scrollHeight,canvas:bounds('#game'),hud:bounds('#status'),bar:bounds('.bar'),controls:bounds('.controls'),touch:matchMedia('(pointer:coarse)').matches};
  });
  assert.ok(layout.scrollH<=layout.h&&layout.scrollW<=layout.w,"No document overflow");
  assert.deepEqual(await target.evaluate(()=>{const c=document.querySelector('#game');const gl=c.getContext('webgl2');return [c.width,c.height,gl.drawingBufferWidth,gl.drawingBufferHeight];}),[960,540,960,540],"Logical framebuffer must not resize with CSS");
  for(const r of [layout.canvas,layout.hud,layout.bar,...(layout.touch?[layout.controls]:[])])
   assert.ok(r.x>=-1&&r.y>=-1&&r.right<=layout.w+1&&r.bottom<=layout.h+1,"Visible layout: "+JSON.stringify(layout));
  assert.ok(Math.abs(layout.canvas.width/layout.canvas.height-16/9)<.02,"Canvas aspect ratio");
  assert.ok(layout.hud.x>=layout.canvas.x&&layout.hud.x-layout.canvas.x<=8&&layout.hud.y>=layout.canvas.y&&layout.hud.y-layout.canvas.y<=8,"HUD at canvas upper left");
  assert.ok(layout.hud.right<=layout.canvas.right+1&&layout.hud.bottom<=layout.canvas.bottom+1,"HUD fits canvas");
 };
 await assertLayout(page);
 await page.setViewportSize({width:1665,height:776});await assertLayout(page);
 // The same logical drawing buffer is used at noninteger presentation scales.
 await page.setViewportSize({width:1333,height:731});await assertLayout(page);
 await page.setViewportSize({width:960,height:680});await assertLayout(page);
 await page.locator("#fullscreen").click();
 await page.waitForFunction(()=>!!document.fullscreenElement);
 await assertLayout(page);
 await page.evaluate(()=>document.exitFullscreen());
 await page.waitForFunction(()=>!document.fullscreenElement);
 const axes=(x,y)=>page.waitForFunction(([x,y])=>window.experiment.movement_x()===x&&window.experiment.movement_y()===y,[x,y]);
 await page.keyboard.down("ArrowUp");await axes(0,-1);
 await page.keyboard.down("KeyD");await axes(1,-1);
 assert.equal(await page.evaluate(()=>{const e=window.experiment;return Number.isInteger(e.render_camera_x())&&Number.isInteger(e.render_camera_y());}),true,"Moving render camera stays on pixel grid");
 await page.waitForFunction(()=>Math.abs(Math.hypot(window.experiment.movement_velocity_x(),window.experiment.movement_velocity_y())-320)<.1);
 await page.keyboard.down("ArrowUp");await axes(1,-1); // repeat ignored
 await page.keyboard.down("KeyA");await axes(-1,-1);
 await page.keyboard.up("KeyA");await axes(1,-1); // restore held right
 await page.keyboard.down("KeyS");await axes(1,1);
 await page.keyboard.up("KeyS");await axes(1,-1); // restore held up
 await page.keyboard.up("KeyD");await axes(0,-1);
 await page.keyboard.up("ArrowUp");await axes(0,0);
 await page.keyboard.down("KeyW");await axes(0,-1);
 await page.keyboard.down("ArrowUp");await axes(0,-1);
 await page.keyboard.up("KeyW");await axes(0,-1); // alias remains held
 await page.keyboard.up("ArrowUp");await axes(0,0);
 await page.keyboard.down("Space");
 await page.waitForFunction(()=>window.experiment.active()&&window.motorGainTargets.some(v=>v>0));
 await page.keyboard.down("KeyD");await axes(1,0);
 await page.waitForFunction(()=>Math.abs(window.experiment.movement_velocity_x()-320)<.1);
 await page.keyboard.up("Space");await page.waitForFunction(()=>!window.experiment.active()&&window.motorGainTargets.at(-1)===0);
 await axes(1,0);
 await page.keyboard.up("KeyD");await axes(0,0);
 await page.locator("#sound").click();
 await page.evaluate(()=>{window.motorGainTargets=[];});
 await page.keyboard.down("Space");await page.waitForFunction(()=>window.experiment.active()&&window.motorGainTargets.length>0);
 assert.ok(!(await page.evaluate(()=>window.motorGainTargets.some(v=>v>0))),"Muted motor must stay silent");
 await page.keyboard.up("Space");await page.waitForFunction(()=>!window.experiment.active());
 await page.locator("#sound").click();
 await page.locator("#reset").click();assert.equal(await page.evaluate(()=>window.experiment.terrain_cut_count()),0);
 const mobile=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true});
 mobile.on("pageerror",e=>errors.push(e.message));await mobile.goto(url);await mobile.waitForFunction(()=>window.experiment);
 await assertLayout(mobile);
 await mobile.setViewportSize({width:844,height:390});await assertLayout(mobile);
 await mobile.setViewportSize({width:390,height:844});await assertLayout(mobile);
 const cdp=await mobile.context().newCDPSession(mobile);
 const a=await mobile.locator("#up").boundingBox(),b=await mobile.locator("#right").boundingBox(),c=await mobile.locator("#saw").boundingBox();
 assert.ok(c,"Touch saw button visible");
 const up={x:a.x+a.width/2,y:a.y+a.height/2,id:1},right={x:b.x+b.width/2,y:b.y+b.height/2,id:2},saw={x:c.x+c.width/2,y:c.y+c.height/2,id:3};
 await cdp.send("Input.dispatchTouchEvent",{type:"touchStart",touchPoints:[up]});
 await mobile.waitForFunction(()=>window.experiment.movement_y()===-1);
 await cdp.send("Input.dispatchTouchEvent",{type:"touchStart",touchPoints:[up,right]});
 await mobile.waitForFunction(()=>window.experiment.movement_y()===-1&&window.experiment.movement_x()===1);
 await cdp.send("Input.dispatchTouchEvent",{type:"touchStart",touchPoints:[up,right,saw]});
 await mobile.waitForFunction(()=>window.experiment.active()&&window.experiment.movement_y()===-1&&window.experiment.movement_x()===1);
 await cdp.send("Input.dispatchTouchEvent",{type:"touchEnd",touchPoints:[]});
 await mobile.waitForFunction(()=>!window.experiment.active()&&window.experiment.movement_y()===0&&window.experiment.movement_x()===0);
 await mobile.close();
 // Existing destruction bot is still available through the regression-test API.
 const result=await page.evaluate(()=>{const e=window.experiment;e.set_saw_enabled(1);e.start_bot();for(let i=0;i<20000&&e.running_bot();++i)e.step(1/60);return e.bot_result();});
 assert.equal(result,1);
 await page.waitForFunction(()=>!document.querySelector("#victory").hidden);
 assert.match(await page.locator("#victory").textContent(),/Congratulations!/);
 await page.locator("#reset").click();
 await page.waitForFunction(()=>document.querySelector("#victory").hidden);
 assert.equal(await page.evaluate(()=>window.experiment.saw_enabled()),1);
 assert.equal(await page.evaluate(()=>document.querySelector("#game").getContext("webgl2").getError()),0);
 // The optional live profiler must provide separate timing/count data without
 // changing the game rules. SwiftShader is not a hardware GPU benchmark.
 await page.goto(url+'/?profile=1');
 await page.waitForFunction(()=>window.gameProfile&&window.gameProfile.peakInstances>0);
 const profile=await page.evaluate(()=>window.gameProfile);
 for(const key of ['frameMs','frameP95Ms','simulationMs','submissionMs','hostMs','peakInstances','dropped'])
   assert.ok(Number.isFinite(profile[key])&&profile[key]>=0,key);
 assert.equal(profile.dropped,0);
 assert.equal(await page.evaluate(()=>window.experiment.remaining()),55);
 console.log('PROFILE_BROWSER_SOFTWARE '+JSON.stringify(profile));
 assert.deepEqual(errors,[]);console.log("PASS WebGL 2, axis rollover, key aliases, motor audio gain, mute, multi-touch saw and destruction bot");
}finally{await browser?.close();await new Promise(resolve=>server.close(resolve));}
