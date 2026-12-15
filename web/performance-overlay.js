addToLibrary({
  recordPerformanceFrame: function (time, duration, ticks, running) {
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

      const reset = () => {
        start = null;
        frames = 0;
        cpuTotal = 0;
        tickTotal = 0;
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

      Module['performanceOverlayFrame'] = (timestamp, cpuTime, executedTicks, active) => {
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
          return;
        }

        ++frames;
        cpuTotal += cpuTime;
        tickTotal += executedTicks;
        const elapsed = timestamp - start;
        if (elapsed >= 1000) {
          panel.textContent =
            'FPS        ' + (frames * 1000 / elapsed).toFixed(1) + '\n' +
            'TPS        ' + (tickTotal * 1000 / elapsed).toFixed(1) + '\n' +
            'Frame      ' + (elapsed / frames).toFixed(2) + ' ms\n' +
            'CPU frame  ' + (cpuTotal / frames).toFixed(2) + ' ms';
          start = timestamp;
          frames = 0;
          cpuTotal = 0;
          tickTotal = 0;
        }
      };
    }

    Module['performanceOverlayFrame'](time, duration, ticks, running);
  }
});
