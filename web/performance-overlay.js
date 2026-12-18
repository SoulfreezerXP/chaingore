addToLibrary({
  recordPerformanceFrame: function (time, duration, ticks, running, discardedMs) {
    if (!Module['performanceOverlayFrame']) {
      const panel = document.createElement('pre');
      panel.textContent = 'Measuring performance...';
      panel.style.cssText = 'position:fixed;top:8px;left:8px;margin:0;padding:8px;' +
        'background:rgba(0,0,0,.8);color:#9ce6a0;font:13px monospace;' +
        'text-align:left;pointer-events:none;z-index:10';
      document.body.appendChild(panel);

      let start = null;
      let frames = 0;
      let cpuTotal = 0;
      let tickTotal = 0;
      let longStart = null, longTicks = 0, discardedTotal = 0;
      let previous = null, maxGap = 0, maxCpu = 0;

      const reset = () => {
        start = null;
        frames = 0;
        cpuTotal = 0;
        tickTotal = 0;
        longStart = null; longTicks = 0; discardedTotal = 0;
        previous = null; maxGap = 0; maxCpu = 0;
        panel.textContent = 'Measuring performance...';
      };

      const onKey = (event) => {
        if (event.code === 'F3') {
          event.preventDefault();
          if (!event.repeat) {
            panel.hidden = !panel.hidden;
            reset();
          }
        }
      };

      document.addEventListener('keydown', onKey, true);
      document.addEventListener('visibilitychange', reset);

      Module['performanceOverlayFrame'] = (timestamp, cpuTime, executedTicks, active, discarded) => {
        if (!active) {
          document.removeEventListener('keydown', onKey, true);
          document.removeEventListener('visibilitychange', reset);
          panel.remove();
          delete Module['performanceOverlayFrame'];
          return;
        }

        if (panel.hidden || document.hidden) {
          return;
        }

        if (start === null) {
          start = timestamp;
          longStart = timestamp; previous = timestamp;
          return;
        }

        ++frames;
        longTicks += executedTicks;
        discardedTotal += discarded;
        maxGap = Math.max(maxGap, timestamp - previous);
        previous = timestamp;
        maxCpu = Math.max(maxCpu, cpuTime);
        cpuTotal += cpuTime;
        tickTotal += executedTicks;
        const elapsed = timestamp - start;
        if (elapsed >= 1000) {
          panel.textContent =
            'FPS        ' + (frames * 1000 / elapsed).toFixed(1) + '\n' +
            'TPS        ' + (tickTotal * 1000 / elapsed).toFixed(1) + '\n' +
            'Frame      ' + (elapsed / frames).toFixed(2) + ' ms\n' +
            'CPU frame  ' + (cpuTotal / frames).toFixed(2) + ' ms\n' +
            'TPS avg    ' + (longTicks * 1000 / (timestamp - longStart)).toFixed(2) + '\n' +
            'Frame max  ' + maxGap.toFixed(2) + ' ms\n' +
            'CPU max    ' + maxCpu.toFixed(2) + ' ms\n' +
            'Lost sim   ' + discardedTotal.toFixed(1) + ' ms';
          window.isoPerf={fps:frames*1000/elapsed,tps:tickTotal*1000/elapsed,averageTps:longTicks*1000/(timestamp-longStart),maxGap,maxCpu,discardedTotal};
          maxGap=0; maxCpu=0;
          start = timestamp;
          frames = 0;
          cpuTotal = 0;
          tickTotal = 0;
        }
      };
    }

    Module['performanceOverlayFrame'](time, duration, ticks, running, discardedMs);
  }
});

addToLibrary({
  recordIsoState: function(x,y,destroyed,particles,length,attacks,remaining,active,blending) {
    window.isoState={x,y,destroyed,particles,length,attacks,remaining,active,blending};
    document.getElementById('remaining').textContent=remaining+' / 55 LEFT';
    document.getElementById('progress-fill').style.width=(remaining/55*100)+'%';
    if (window.isoAudioUpdate) window.isoAudioUpdate(active);
    document.getElementById('status').textContent='FRAGMENTS '+destroyed+'  |  PARTICLES '+particles+'  |  SAW '+length.toFixed(1)+'  |  BLEND '+(blending?'ON':'OFF');
    const c=document.getElementById('map').getContext('2d');
    c.clearRect(0,0,128,128);
    c.strokeStyle='#807c72';c.lineWidth=2;
    // Match the horizontal movement axes of the isometric gameplay camera.
    const scale=60/160;
    c.save();
    c.transform(scale,scale,scale,-scale,64,64);
    c.fillStyle='#31432b';
    c.fillRect(-80,-80,160,160);
    c.fillStyle='#645641';
    c.fillRect(-80,-2,160,4);
    c.fillRect(-2,-80,4,160);
    c.lineWidth=1/(Math.SQRT2*scale);
    for(const [cx,cy] of [[7,0],[-50,8],[50,8],[-8,-50],[8,50]]) {
      c.strokeRect(cx-6,cy-6,12,12);
    }
    c.restore();
    c.fillStyle='#ffcf80';c.beginPath();
    c.arc(64+(x+y)*scale,64+(x-y)*scale,3,0,Math.PI*2);c.fill();
  }
});

addToLibrary({
  recordCollisionState: function(contact,tests,visible) {
    window.isoCollision={contact,tests,visible};
    let panel=document.getElementById('collision-debug');
    if (!panel) {
      panel=document.createElement('pre'); panel.id='collision-debug';
      panel.style.cssText='position:fixed;bottom:8px;left:8px;background:#000b;color:#9ce6a0;padding:8px;z-index:10;pointer-events:none';
      document.body.appendChild(panel);
    }
    panel.hidden=!visible;
    panel.textContent='CONTACT '+contact+' | SHAPE TESTS / TICK '+tests;
  }
});

addToLibrary({
  recordWorldState: function(total,active,visible,shadows,x,y) {
    window.isoWorld={total,active,visible,shadows,x,y};
  },
  recordEffectsState: function(particles,decals,wallDecals,emitters,lights,furniture,lamps,enemyLights) {
    window.isoEffects={particles,decals,wallDecals,emitters,lights,furniture,lamps,enemyLights};
  }
});
