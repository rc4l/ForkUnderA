// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Two corrections to Emscripten 4.0.0's OpenAL (AL, from library_openal.js), linked with --post-js: a sound paused twice resumes where it was, and music is scheduled far enough ahead to play through a late frame.
(function () {
  const AL_PLAYING = 0x1012;
  const AL_STATIC = 0x1028;

  // [rc4l] Seconds of queued audio handed to the browser ahead of time, over the second a page in the background waits between its timers; Emscripten's 0.1 left gaps after any frame longer than that.
  const LOOKAHEAD = 2;

  // [rc4l] How far into its buffer a source is: Emscripten counts from the last resume alone, so what a buffer had played before that is added, except to a static loop, which it counts from the start.
  function ComputeBufferOffset(sinceResume, resumedAt, staticLoop) {
    return staticLoop ? sinceResume : sinceResume + resumedAt;
  }

  function correct(al) {
    const update = al.updateSourceTime;
    al.updateSourceTime = function (src) {
      const now = update(src);
      const playing = src.state === AL_PLAYING && src.audioQueue[0];
      if (playing) src.bufOffset = ComputeBufferOffset(src.bufOffset, playing._startOffset, src.type === AL_STATIC && src.looping);
      return now;
    };
    al.QUEUE_LOOKAHEAD = LOOKAHEAD;
  }

  // [rc4l] A test takes the functions; the engine's module corrects its own AL.
  if (typeof AL === 'undefined') module.exports = { ComputeBufferOffset, correct, LOOKAHEAD };
  else correct(AL);
})();
