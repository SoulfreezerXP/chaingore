// Short effects share decoded buffers. Music stays compressed until playback.
addToLibrary({
  $webAudio: {
    context: null,
    effects: new Map(),
    musicBus: null,
    outgoing: null,
    music: null,
    gamePaused: false,
    paused: false,
    listening: false,

    listen() {
      if (webAudio.listening) return;
      webAudio.listening = true;
      window.addEventListener('keydown', webAudio.unlock);
      window.addEventListener('pointerdown', webAudio.unlock);
      window.addEventListener('blur', webAudio.syncPlayback);
      window.addEventListener('focus', webAudio.syncPlayback);
      webAudio.syncPlayback();
    },

    // Two windows can both be visible. Only the focused one owns playback.
    // Regaining focus must never override an explicit engine pause.
    syncPlayback() {
      webAudio.paused = webAudio.gamePaused || !document.hasFocus();
      if (!webAudio.paused) {
        webAudio.unlock();
        return;
      }
      webAudio.music?.audio.pause();
      webAudio.outgoing?.audio.pause();
      webAudio.context?.suspend().catch(console.warn);
    },

    ensureContext() {
      if (!webAudio.context) {
        webAudio.context = new AudioContext();
        if (webAudio.paused) webAudio.context.suspend().catch(console.warn);
      }
      return webAudio.context;
    },

    unlock() {
      if (webAudio.paused) return;
      const ctx = webAudio.context;
      if (ctx && ctx.state === 'suspended') ctx.resume().catch(console.warn);
      webAudio.resumeTrack(webAudio.music);
      webAudio.resumeTrack(webAudio.outgoing);
    },

    resumeTrack(track) {
      if (track?.audio.paused) {
        track.audio.play().catch(error => {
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
      const ctx = webAudio.ensureContext();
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

    // Keep an interrupted ramp continuous, including on repeated hits.
    ramp(param, target, seconds) {
      const now = webAudio.context.currentTime;
      const current = param.value;
      param.cancelScheduledValues(now);
      param.setValueAtTime(current, now);
      param.linearRampToValueAtTime(target, now + seconds);
    },

    disposeTrack(track) {
      if (!track) return;
      track.audio.onplaying = track.audio.ontimeupdate = track.audio.onerror = null;
      track.audio.pause();
      track.source?.disconnect();
      track.gain?.disconnect();
      URL.revokeObjectURL(track.audio.src);
      track.audio.removeAttribute('src');
      track.audio.load();
    },

    stopOutgoing() {
      webAudio.disposeTrack(webAudio.outgoing);
      webAudio.outgoing = null;
    },

    stopMusic() {
      webAudio.stopOutgoing();
      webAudio.disposeTrack(webAudio.music);
      webAudio.music = null;
      webAudio.musicBus?.disconnect();
      webAudio.musicBus = null;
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
  webPlayMusic(soundId, bytes, byteCount, fadeSeconds, startSeconds) {
    if (typeof Audio === 'undefined') return;
    webAudio.listen();
    // Stream compressed music through independent gains. The shared bus lets
    // short accents duck both tracks without cancelling either fade.
    const ctx = window.AudioContext && webAudio.ensureContext();
    if (ctx && !webAudio.musicBus) {
      webAudio.musicBus = ctx.createGain();
      webAudio.musicBus.connect(ctx.destination);
    }
    const blob = new Blob([HEAPU8.subarray(bytes, bytes + byteCount)], {type: 'audio/mpeg'});
    const audio = new Audio(URL.createObjectURL(blob));
    audio.loop = true;
    // Set the initial playback position once, before the first play request.
    if (startSeconds > 0) audio.currentTime = startSeconds;
    const track = {soundId, audio};
    const fade = ctx && fadeSeconds > 0;
    if (ctx) {
      track.source = ctx.createMediaElementSource(audio);
      track.gain = ctx.createGain();
      track.gain.gain.value = fade ? 0 : 1;
      track.source.connect(track.gain);
      track.gain.connect(webAudio.musicBus);
    }

    // Only the two audible tracks can survive a replacement. If the previous
    // request never started, keep the original outgoing track instead.
    if (webAudio.music?.audio.onplaying) {
      webAudio.disposeTrack(webAudio.music);
    } else {
      webAudio.stopOutgoing();
      webAudio.outgoing = webAudio.music;
    }
    webAudio.music = track;
    if (!fade) webAudio.stopOutgoing();
    audio.onerror = () => {
      if (webAudio.music !== track) return;
      console.warn('Cannot play music', soundId);
      webAudio.disposeTrack(track);
      webAudio.music = webAudio.outgoing;
      webAudio.outgoing = null;
      if (webAudio.music?.gain) webAudio.ramp(webAudio.music.gain.gain, 1, 0.05);
    };
    if (fade) {
      // Wait until playback actually starts, including after an autoplay block.
      audio.onplaying = () => {
        audio.onplaying = null;
        webAudio.ramp(track.gain.gain, 1, fadeSeconds);
        if (!webAudio.outgoing) return;
        webAudio.ramp(webAudio.outgoing.gain.gain, 0, fadeSeconds);
        const end = ctx.currentTime + fadeSeconds;
        // Only cleanup depends on media events. The audio clock runs both
        // ramps and stops advancing when the game suspends the context.
        audio.ontimeupdate = () => {
          if (ctx.currentTime < end) return;
          audio.ontimeupdate = null;
          if (webAudio.music === track) webAudio.stopOutgoing();
        };
      };
    }
    webAudio.unlock();
  },

  webStopMusic__deps: ['$webAudio'],
  webStopMusic(fadeSeconds) {
    const track = webAudio.music;
    if (!track?.gain || !fadeSeconds || track.audio.paused) {
      webAudio.stopMusic();
      return;
    }
    // Cancel pending crossfade callbacks. A subsequent play owns its own
    // envelope, even if it starts before this fade has finished.
    track.audio.onplaying = track.audio.onerror = null;
    const end = webAudio.context.currentTime + fadeSeconds;
    webAudio.ramp(track.gain.gain, 0, fadeSeconds);
    if (webAudio.outgoing?.gain)
      webAudio.ramp(webAudio.outgoing.gain.gain, 0, fadeSeconds);
    track.audio.ontimeupdate = () => {
      if (webAudio.music === track && webAudio.context.currentTime >= end)
        webAudio.stopMusic();
    };
  },

  webDuckMusic__deps: ['$webAudio'],
  webDuckMusic(gain, recoverySeconds, holdSeconds) {
    if (!webAudio.music || !webAudio.musicBus || webAudio.paused) return;
    const level = webAudio.musicBus.gain;
    const attack = 0.018;
    const target = Math.min(gain, level.value);
    webAudio.ramp(level, target, attack);
    const release = webAudio.context.currentTime + attack + holdSeconds;
    if (holdSeconds > 0) level.setValueAtTime(target, release);
    level.linearRampToValueAtTime(1, release + recoverySeconds);
  },

  webReleaseSound__deps: ['$webAudio'],
  webReleaseSound(soundId) {
    if (webAudio.music?.soundId === soundId) webAudio.stopMusic();
    else if (webAudio.outgoing?.soundId === soundId) webAudio.stopOutgoing();
    const effect = webAudio.effects.get(soundId);
    if (!effect) return;
    webAudio.effects.delete(soundId);
    for (const voice of effect.voices) voice.stop();
  },

  webPauseSounds__deps: ['$webAudio'],
  webPauseSounds(paused) {
    webAudio.gamePaused = !!paused;
    webAudio.syncPlayback();
  },

  webReleaseSounds__deps: ['$webAudio'],
  webReleaseSounds() {
    if (webAudio.listening) {
      window.removeEventListener('keydown', webAudio.unlock);
      window.removeEventListener('pointerdown', webAudio.unlock);
      window.removeEventListener('blur', webAudio.syncPlayback);
      window.removeEventListener('focus', webAudio.syncPlayback);
    }
    webAudio.listening = false;
    webAudio.stopMusic();
    webAudio.effects.clear();
    if (webAudio.context) webAudio.context.close().catch(console.warn);
    webAudio.context = null;
    webAudio.gamePaused = false;
    webAudio.paused = false;
  }
});
