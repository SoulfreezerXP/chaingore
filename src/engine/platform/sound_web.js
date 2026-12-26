// Short effects share decoded buffers. Music stays compressed until playback.
addToLibrary({
  $webAudio__deps: ['$FS'],
  $webAudio: {
    context: null,
    effects: new Map(),
    loops: new Map(),
    music: null,
    paused: false,
    listening: false,

    listen() {
      if (webAudio.listening) return;
      webAudio.listening = true;
      window.addEventListener('keydown', webAudio.unlock);
      window.addEventListener('pointerdown', webAudio.unlock);
    },

    unlock() {
      if (webAudio.paused) return;
      const ctx = webAudio.context;
      if (ctx && ctx.state === 'suspended') ctx.resume().catch(console.warn);
      const music = webAudio.music;
      if (music && music.paused) {
        music.play().catch(error => {
          if (error.name !== 'NotAllowedError' && error.name !== 'AbortError')
            console.warn(error);
        });
      }
    },

    buffer(path) {
      if (webAudio.effects.has(path)) return webAudio.effects.get(path);
      if (typeof window === 'undefined' || !window.AudioContext || !FS.analyzePath(path).exists) return null;
      webAudio.listen();
      const ctx = webAudio.context || (webAudio.context = new AudioContext());
      const buffer = ctx.decodeAudioData(FS.readFile(path).buffer).catch(error => {
        console.warn('Cannot decode sound', path, error);
        return null;
      });
      webAudio.effects.set(path, buffer);
      return buffer;
    },

    stopMusic() {
      if (!webAudio.music) return;
      webAudio.music.pause();
      URL.revokeObjectURL(webAudio.music.src);
      webAudio.music = null;
    }
  },

  webPreloadSound__deps: ['$webAudio', '$UTF8ToString'],
  webPreloadSound(path) {
    webAudio.buffer(UTF8ToString(path));
  },

  webPlaySound__deps: ['$webAudio', '$UTF8ToString'],
  webPlaySound(path) {
    const pending = webAudio.buffer(UTF8ToString(path));
    if (!pending || webAudio.paused) return;
    const ctx = webAudio.context;
    pending.then(buffer => {
      if (!buffer || ctx !== webAudio.context || webAudio.paused ||
          ctx.state !== 'running') return;
      const voice = ctx.createBufferSource();
      voice.buffer = buffer;
      voice.connect(ctx.destination);
      voice.start();
    });
  },

  webStartSoundLoop__deps: ['$webAudio', '$UTF8ToString'],
  webStartSoundLoop(pointer) {
    const path = UTF8ToString(pointer);
    if (webAudio.loops.has(path)) return;
    const pending = webAudio.buffer(path);
    if (!pending) return;
    const ctx = webAudio.context;
    const entry = {};
    webAudio.loops.set(path, entry);
    pending.then(buffer => {
      // A stop or replacement may have happened while decoding.
      if (webAudio.loops.get(path) !== entry) return;
      if (!buffer) {
        webAudio.loops.delete(path);
        return;
      }
      const voice = entry.voice = ctx.createBufferSource();
      const gain = entry.gain = ctx.createGain();
      voice.buffer = buffer;
      voice.loop = true;
      voice.connect(gain);
      gain.connect(ctx.destination);
      gain.gain.setValueAtTime(0, ctx.currentTime);
      gain.gain.linearRampToValueAtTime(1, ctx.currentTime + 0.045);
      voice.start();
    });
  },

  webStopSoundLoop__deps: ['$webAudio', '$UTF8ToString'],
  webStopSoundLoop(pointer) {
    const path = UTF8ToString(pointer);
    const entry = webAudio.loops.get(path);
    webAudio.loops.delete(path);
    if (!entry?.voice) return;
    const now = webAudio.context.currentTime;
    const level = entry.gain.gain;
    const current = level.value;
    level.cancelScheduledValues(now);
    level.setValueAtTime(current, now);
    level.linearRampToValueAtTime(0, now + 0.12);
    entry.voice.stop(now + 0.12);
  },

  webPlayMusic__deps: ['$webAudio', '$UTF8ToString', '$FS'],
  webPlayMusic(pointer) {
    const path = UTF8ToString(pointer);
    if (typeof Audio === 'undefined' || !FS.analyzePath(path).exists) return;
    webAudio.stopMusic();
    webAudio.listen();
    const blob = new Blob([FS.readFile(path)], {type: 'audio/mpeg'});
    const music = webAudio.music = new Audio(URL.createObjectURL(blob));
    music.loop = true;
    webAudio.unlock();
  },

  webPauseSounds__deps: ['$webAudio'],
  webPauseSounds(paused) {
    webAudio.paused = !!paused;
    if (!paused) {
      webAudio.unlock();
      return;
    }
    if (webAudio.music) webAudio.music.pause();
    if (webAudio.context) webAudio.context.suspend().catch(console.warn);
  },

  webReleaseSounds__deps: ['$webAudio'],
  webReleaseSounds() {
    if (webAudio.listening) {
      window.removeEventListener('keydown', webAudio.unlock);
      window.removeEventListener('pointerdown', webAudio.unlock);
    }
    webAudio.listening = false;
    webAudio.stopMusic();
    webAudio.effects.clear();
    webAudio.loops.clear();
    if (webAudio.context) webAudio.context.close().catch(console.warn);
    webAudio.context = null;
    webAudio.paused = false;
  }
});
