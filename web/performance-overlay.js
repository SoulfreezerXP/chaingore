// Non-blocking, bounded GPU timer sampling. No glFinish/readback stalls.
addToLibrary({
  beginPerformanceGpu__deps: ['$GL'],
  beginPerformanceGpu: function (pass) {
    const gl = GL.currentContext && GL.currentContext.GLctx;
    if (!gl) return;
    let state = Module['performanceGpu'];
    if (!state || state.gl !== gl) {
      state = {gl, ext: gl.getExtension('EXT_disjoint_timer_query_webgl2'),
        enabled: true, frame: 0, sampled: false, pending: [],
        active: null, samples: [[], []]};
      Module['performanceGpu'] = state;
    }
    const ext = state.ext;
    if (!ext || !state.enabled || document.hidden) return;
    if (pass === 0) {
      state.sampled = (++state.frame % 8 === 0);
      if (!state.sampled) return;
      if (gl.getParameter(ext.GPU_DISJOINT_EXT)) {
        for (const entry of state.pending) gl.deleteQuery(entry.query);
        state.pending.length = 0;
        state.samples = [[], []];
        state.sampled = false;
        return;
      }
      while (state.pending.length) {
        const entry = state.pending[0];
        if (!gl.getQueryParameter(entry.query, gl.QUERY_RESULT_AVAILABLE)) break;
        const ms = gl.getQueryParameter(entry.query, gl.QUERY_RESULT) / 1e6;
        if (Number.isFinite(ms) && ms >= 0) state.samples[entry.pass].push(ms);
        gl.deleteQuery(entry.query);
        state.pending.shift();
      }
    }
    if (!state.sampled || state.active || state.pending.length >= 8) return;
    const query = gl.createQuery();
    if (!query) return;
    gl.beginQuery(ext.TIME_ELAPSED_EXT, query);
    state.active = {query, pass};
  },
  endPerformanceGpu: function () {
    const state = Module['performanceGpu'];
    if (!state || !state.active) return;
    state.gl.endQuery(state.ext.TIME_ELAPSED_EXT);
    state.pending.push(state.active);
    state.active = null;
  }
});

addToLibrary({
  recordPerformanceFrame: function (time, duration, ticks, running, discardedMs,
      simulationMs, submissionMs, rendererMs, drawCalls, triangles,
      shadowDrawCalls, shadowTriangles, meshUploads, textureUploads) {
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
      let totals = Array(9).fill(0);
      let gaps = [];
      const percentile = (sorted, p) => sorted[Math.max(0, Math.ceil(sorted.length * p) - 1)];
      const resetGpu = () => {
        const gpu = Module['performanceGpu'];
        if (!gpu) return;
        gpu.enabled = !panel.hidden && !document.hidden;
        for (const entry of gpu.pending) gpu.gl.deleteQuery(entry.query);
        gpu.pending.length = 0;
        gpu.samples = [[], []];
      };
      let tickTotal = 0;
      let longStart = null, longTicks = 0, discardedTotal = 0;
      let previous = null, maxGap = 0, maxCpu = 0;

      const reset = () => {
        start = null;
        frames = 0;
        cpuTotal = 0;
        totals.fill(0);
        gaps = [];
        resetGpu();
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

      Module['performanceOverlayFrame'] = (timestamp, cpuTime, executedTicks, active, discarded, metrics) => {
        if (!active) {
          document.removeEventListener('keydown', onKey, true);
          document.removeEventListener('visibilitychange', reset);
          panel.hidden = true;
          resetGpu();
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
        const gap = timestamp - previous;
        maxGap = Math.max(maxGap, gap);
        gaps.push(gap);
        for (let i = 0; i < totals.length; ++i) totals[i] += metrics[i];
        previous = timestamp;
        maxCpu = Math.max(maxCpu, cpuTime);
        cpuTotal += cpuTime;
        tickTotal += executedTicks;
        const elapsed = timestamp - start;
        if (elapsed >= 1000) {
          const sorted = gaps.slice().sort((a,b) => a-b);
          const p50 = percentile(sorted, .50), p95 = percentile(sorted, .95), p99 = percentile(sorted, .99);
          const [simulation, submission, renderer, draws, tris, shadowDraws, shadowTris] =
            totals.slice(0,7).map(value => value / frames);
          const gpu = Module['performanceGpu'];
          const gpuSummary = samples => samples.length ? {
            mean: samples.reduce((a,b) => a+b,0)/samples.length,
            max: Math.max(...samples), count: samples.length
          } : null;
          const shadowGpu = gpuSummary(gpu?.samples[0] || []);
          const mainGpu = gpuSummary(gpu?.samples[1] || []);
          if (gpu) gpu.samples = [[], []];
          const ms = value => value.toFixed(2);
          const gpuText = value => value ? ms(value.mean) + ' / ' + ms(value.max) +
            ' ms (' + value.count + ')' : (gpu?.ext ? 'no valid samples' : 'unsupported');
          panel.textContent =
            'FPS        ' + (frames * 1000 / elapsed).toFixed(1) + '\n' +
            'TPS        ' + (tickTotal * 1000 / elapsed).toFixed(1) + '\n' +
            'Frame      ' + (elapsed / frames).toFixed(2) + ' ms\n' +
            'CPU frame  ' + (cpuTotal / frames).toFixed(2) + ' ms\n' +
            'TPS avg    ' + (longTicks * 1000 / (timestamp - longStart)).toFixed(2) + '\n' +
            'Frame max  ' + maxGap.toFixed(2) + ' ms\n' +
            'CPU max    ' + maxCpu.toFixed(2) + ' ms\n' +
            'Lost sim   ' + discardedTotal.toFixed(1) + ' ms\n' +
            'Frame p50/95/99 ' + ms(p50) + ' / ' + ms(p95) + ' / ' + ms(p99) + ' ms\n' +
            'CPU sim/queue/GL ' + ms(simulation) + ' / ' + ms(submission) + ' / ' + ms(renderer) + ' ms\n' +
            'GPU shadow+prep ' + gpuText(shadowGpu) + '\n' +
            'GPU main        ' + gpuText(mainGpu) + '\n' +
            'Draws total/shadow ' + Math.round(draws) + ' / ' + Math.round(shadowDraws) + '\n' +
            'Tris total/shadow  ' + Math.round(tris) + ' / ' + Math.round(shadowTris) + '\n' +
            'Uploads mesh/tex   ' + totals[7] + ' / ' + totals[8];
          window.isoPerf={fps:frames*1000/elapsed,tps:tickTotal*1000/elapsed,averageTps:longTicks*1000/(timestamp-longStart),maxGap,maxCpu,discardedTotal,p50,p95,p99,
            cpuFrame:cpuTotal/frames,simulation,submission,renderer,
            shadowGpu,mainGpu,draws,tris,shadowDraws,shadowTris,
            meshUploads:totals[7],textureUploads:totals[8]};
          maxGap=0; maxCpu=0;
          start = timestamp;
          frames = 0;
          cpuTotal = 0;
          totals.fill(0);
          gaps = [];
          tickTotal = 0;
        }
      };
    }

    Module['performanceOverlayFrame'](time, duration, ticks, running, discardedMs,
      [simulationMs, submissionMs, rendererMs, drawCalls, triangles,
       shadowDrawCalls, shadowTriangles, meshUploads, textureUploads]);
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
