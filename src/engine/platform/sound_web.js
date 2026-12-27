// Short effects share decoded buffers. Music stays compressed until playback.
addToLibrary({
  $webAudio: {
    context: null,
    effects: new Map(),
    musicId: null,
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

    loadEffect(soundId, bytes, byteCount) {
      const cached = webAudio.effects.get(soundId);
      if (cached) return cached;
      if (typeof window === 'undefined' || !window.AudioContext) return null;
      webAudio.listen();
      const ctx = webAudio.context || (webAudio.context = new AudioContext());
      // The decoder takes ownership. Never keep a view into the Wasm heap.
      const encoded = HEAPU8.slice(bytes, bytes + byteCount).buffer;
      const buffer = ctx.decodeAudioData(encoded).catch(error => {
        console.warn('Cannot decode sound', soundId, error);
        return null;
      });
      const effect = {buffer, voices: new Set(), loop: null};
      webAudio.effects.set(soundId, effect);
      return effect;
    },

    createVoice(effect, buffer) {
      const voice = webAudio.context.createBufferSource();
      voice.buffer = buffer;
      effect.voices.add(voice);
      voice.onended = () => effect.voices.delete(voice);
      return voice;
    },

    stopMusic() {
      if (!webAudio.music) return;
      webAudio.music.pause();
      URL.revokeObjectURL(webAudio.music.src);
      webAudio.music = null;
      webAudio.musicId = null;
    }
  },

  webPreloadSound__deps: ['$webAudio'],
  webPreloadSound(soundId, bytes, byteCount) {
    webAudio.loadEffect(soundId, bytes, byteCount);
  },

  webPlaySound__deps: ['$webAudio'],
  webPlaySound(soundId, bytes, byteCount) {
    const effect = webAudio.loadEffect(soundId, bytes, byteCount);
    if (!effect || webAudio.paused) return;
    effect.buffer.then(buffer => {
      if (!buffer || webAudio.effects.get(soundId) !== effect ||
          webAudio.paused || webAudio.context.state !== 'running') return;
      const voice = webAudio.createVoice(effect, buffer);
      voice.connect(webAudio.context.destination);
      voice.start();
    });
  },

  webStartSoundLoop__deps: ['$webAudio'],
  webStartSoundLoop(soundId, bytes, byteCount) {
    const effect = webAudio.loadEffect(soundId, bytes, byteCount);
    if (!effect || effect.loop) return;
    const entry = effect.loop = {};
    effect.buffer.then(buffer => {
      // A stop, replacement or release may have happened while decoding.
      if (webAudio.effects.get(soundId) !== effect || effect.loop !== entry) return;
      if (!buffer) {
        effect.loop = null;
        return;
      }
      const ctx = webAudio.context;
      const voice = entry.voice = webAudio.createVoice(effect, buffer);
      const gain = entry.gain = ctx.createGain();
      voice.loop = true;
      voice.connect(gain);
      gain.connect(ctx.destination);
      gain.gain.setValueAtTime(0, ctx.currentTime);
      gain.gain.linearRampToValueAtTime(1, ctx.currentTime + 0.045);
      voice.start();
    });
  },

  webStopSoundLoop__deps: ['$webAudio'],
  webStopSoundLoop(soundId) {
    const effect = webAudio.effects.get(soundId);
    if (!effect?.loop) return;
    const entry = effect.loop;
    effect.loop = null;
    if (!entry.voice) return;
    const now = webAudio.context.currentTime;
    const level = entry.gain.gain;
    const current = level.value;
    level.cancelScheduledValues(now);
    level.setValueAtTime(current, now);
    level.linearRampToValueAtTime(0, now + 0.12);
    entry.voice.stop(now + 0.12);
  },

  webPlayMusic__deps: ['$webAudio'],
  webPlayMusic(soundId, bytes, byteCount) {
    if (typeof Audio === 'undefined') return;
    webAudio.stopMusic();
    webAudio.listen();
    const blob = new Blob([HEAPU8.subarray(bytes, bytes + byteCount)], {type: 'audio/mpeg'});
    const music = webAudio.music = new Audio(URL.createObjectURL(blob));
    webAudio.musicId = soundId;
    music.loop = true;
    webAudio.unlock();
  },

  webReleaseSound__deps: ['$webAudio'],
  webReleaseSound(soundId) {
    if (webAudio.musicId === soundId) webAudio.stopMusic();
    const effect = webAudio.effects.get(soundId);
    if (!effect) return;
    webAudio.effects.delete(soundId);
    for (const voice of effect.voices) voice.stop();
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
    if (webAudio.context) webAudio.context.close().catch(console.warn);
    webAudio.context = null;
    webAudio.paused = false;
  }
});
