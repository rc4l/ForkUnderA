# openal-sound

The engine's sound renderer over OpenAL: `oalsound.{h,cpp}`, the libsndfile and mpg123 decoders, and
the sinks it can play through. A browser build runs it over Emscripten's own OpenAL.

## In a browser

- `webqueue.js`: two corrections to Emscripten 4.0.0's `library_openal.js`, linked with `--post-js`.
  - A sound paused twice resumes where it was. Emscripten counted only the time since the last resume,
    so each later pause sent it back by all it had played before.
  - Queued music is handed to the browser 2 seconds ahead instead of 0.1, so it plays on through a late
    frame, and through the once-a-second frames of a page in the background.
- `OpenALSoundStream` keeps 8 music buffers there instead of 4, or 1.6 seconds (`streambuffers_web.cpp`,
  `streambuffers_desktop.cpp`). It starts with 4, as on a desktop, and adds one an update
  (`ComputeStreamGrows`), so a song starts no later than it did.
  Volume and pause still act at once: both reach what is already queued.

## Tests

- `computation/oal_playback_compute_test.cpp`: the playback math, and when a stream grows.
- `tools/web/test/webqueue.test.mjs`: the script over a stand-in for Emscripten's OpenAL.

## In-place engine edits

- `src/CMakeLists.txt`: which `streambuffers_*.cpp` is built, and the `--post-js` line and its `LINK_DEPENDS`. Check `webqueue.js` against
  `library_openal.js` when the pinned Emscripten changes: it wraps `AL.updateSourceTime` and sets
  `AL.QUEUE_LOOKAHEAD`.
