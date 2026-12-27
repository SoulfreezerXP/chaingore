addToLibrary({
  $webWindow: {
    changingFullscreen: false,
    lockRequested: false,

    lockPointer() {
      if (!webWindow.lockRequested || document.pointerLockElement) return;
      webWindow.lockRequested = false;
      // A refused request can be retried on a fresh press.
      Module.canvas.requestPointerLock?.()?.catch(() => {});
    },

    enterFullscreen() {
      // Fullscreen consumes user activation in Chromium. Firefox on X11,
      // however, can abort in XFixes when the pointer is already locked.
      const lockLast = /X11.*Firefox\//.test(navigator.userAgent);
      if (!lockLast) webWindow.lockPointer();
      const finish = () => {
        webWindow.changingFullscreen = false;
        webWindow.lockPointer();
      };
      Module.canvas.requestFullscreen().then(finish, finish);
    }
  },

  webRequestFullscreen__deps: ['$webWindow'],
  webRequestFullscreen() {
    if (webWindow.changingFullscreen || document.fullscreenElement ||
        !Module.canvas.requestFullscreen) return;
    webWindow.changingFullscreen = true;
    // Collect both requests from the same update before the next browser task.
    queueMicrotask(webWindow.enterFullscreen);
  },

  webSetRelativeMouse__deps: ['$webWindow'],
  webSetRelativeMouse(enabled) {
    webWindow.lockRequested = !!enabled;
    if (!enabled && document.pointerLockElement) document.exitPointerLock();
    if (!webWindow.changingFullscreen) webWindow.lockPointer();
  }
});
