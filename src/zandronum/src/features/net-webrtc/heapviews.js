// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] datachannel-wasm reads Module.HEAPU8 and Module.HEAPU32, which a pthread build refreshes only when the engine's own code next looks, so these getters refresh them first and a message that lands after another thread grew memory is not written through a stale view.
['HEAPU8', 'HEAPU32'].forEach(function (name) {
  Object.defineProperty(Module, name, {
    configurable: true,
    get: function () {
      if (wasmMemory.buffer != HEAP8.buffer) updateMemoryViews();
      return name == 'HEAPU8' ? HEAPU8 : HEAPU32;
    },
    // [rc4l] updateMemoryViews assigns these too, and the getter already returns what it made.
    set: function () {},
  });
});
