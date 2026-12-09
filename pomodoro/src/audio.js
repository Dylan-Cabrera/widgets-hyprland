let sharedAudioCtx = null;

function getAudioContext() {
  if (typeof window === 'undefined') return null;
  const AudioCtx = window.AudioContext || window.webkitAudioContext;
  if (!AudioCtx) return null;
  if (!sharedAudioCtx) {
    sharedAudioCtx = new AudioCtx();
  }
  if (sharedAudioCtx.state === 'suspended') {
    sharedAudioCtx.resume().catch(() => {});
  }
  return sharedAudioCtx;
}

/**
 * Plays a gentle synthesized completion chime via Web Audio API (100% offline).
 * @param {'focus'|'shortBreak'|'longBreak'} completedMode
 */
export function playCompletionChime(completedMode = 'focus') {
  const ctx = getAudioContext();
  if (!ctx) return;

  const now = ctx.currentTime;
  // Uplifting major triad for Focus completion; softer two-note cadence for breaks
  const notes =
    completedMode === 'focus'
      ? [523.25, 659.25, 783.99, 1046.5] // C5, E5, G5, C6
      : [440, 587.33]; // A4, D5

  notes.forEach((freq, index) => {
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();

    osc.type = 'sine';
    osc.frequency.setValueAtTime(freq, now + index * 0.12);

    const start = now + index * 0.12;
    gain.gain.setValueAtTime(0.0001, start);
    gain.gain.exponentialRampToValueAtTime(0.14, start + 0.025);
    gain.gain.exponentialRampToValueAtTime(0.0001, start + 0.42);

    osc.connect(gain);
    gain.connect(ctx.destination);

    osc.start(start);
    osc.stop(start + 0.45);
  });
}
