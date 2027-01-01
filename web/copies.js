// [rc4l] The files the page writes into the engine's file system while a download's thread waits for them (Module.fuaCopies, zx_pagecopy_web.cpp).
'use strict';

(function (root) {
  // [rc4l] A copy's states, as zx_pagecopy_web.cpp reads them.
  const COPY = { running: 0, copied: 1, notThere: 2, failed: 3, tooLarge: 4 };

  // [rc4l] Every copy by its number: start runs work, which is given the copy ({ at, total, dropped, signal, stop }) and resolves to the state it ended in, and drop ends one early.
  function copies() {
    const all = new Map();
    let last = 0;
    return {
      start(work) {
        const id = ++last, stopping = new AbortController();
        const copy = { state: COPY.running, at: 0, total: -1, dropped: false, signal: stopping.signal, stop: () => stopping.abort() };
        all.set(id, copy);
        work(copy).then((state) => { copy.state = state; });
        return id;
      },
      // [rc4l] An ended copy's state is given once, and it is then forgotten.
      state(id) {
        const { state } = all.get(id) ?? { state: COPY.notThere };
        if (state !== COPY.running) all.delete(id);
        return state;
      },
      at: (id) => all.get(id)?.at ?? 0,
      total: (id) => all.get(id)?.total ?? -1,
      drop(id) {
        const copy = all.get(id);
        if (!copy) return;
        all.delete(id);
        copy.dropped = true;
        copy.stop();
      },
    };
  }

  const api = { COPY, copies };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaCopies = api;
})(typeof window !== 'undefined' ? window : globalThis);
