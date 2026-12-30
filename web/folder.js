// [rc4l] A folder of the player's own that the page may use, where the browser has a folder picker (Chrome and Edge): kept between visits, looked through for WADs, and where downloads are saved.
'use strict';

(function (root) {
  const { database } = typeof require === 'function' ? require('./db.js') : root.FuaDb;
  const { COPY } = typeof require === 'function' ? require('./copies.js') : root.FuaCopies;
  const DB = 'fua-folder', STORE = 'folder', KEY = 'chosen';
  // [rc4l] How deep and how far a search goes, for a player who gives a folder with everything in it.
  const DEPTH = 5, ENTRIES = 20000;
  const ACCESS = { mode: 'readwrite' };

  // [rc4l] Every file called name (in lower case) under dir, the nearest first; a folder that cannot be read is passed over.
  async function find(dir, name, { depth = DEPTH, entries = ENTRIES } = {}) {
    const found = [];
    let level = [dir], seen = 0;
    for (let d = 0; d <= depth && level.length; d++) {
      const next = [];
      for (const folder of level) {
        try {
          for await (const entry of folder.values()) {
            if (++seen > entries) return found;
            if (entry.kind === 'directory') next.push(entry);
            else if (entry.name.toLowerCase() === name) found.push(await entry.getFile());
          }
        } catch { /* passed over */ }
      }
      level = next;
    }
    return found;
  }

  // [rc4l] A dropped entry (webkitGetAsEntry) in the shape of a folder picker's handle, so find looks through either.
  function fromEntry(entry) {
    const { name } = entry;
    if (!entry.isDirectory) return { kind: 'file', name, getFile: () => new Promise((ok, no) => entry.file(ok, no)) };
    return {
      kind: 'directory',
      name,
      async* values() {
        const reader = entry.createReader();
        for (;;) {
          const some = await new Promise((ok, no) => reader.readEntries(ok, no));
          if (!some.length) return;
          for (const e of some) yield fromEntry(e);
        }
      },
    };
  }

  // [rc4l] One record kept in IndexedDB, which can hold a folder's handle where localStorage cannot.
  function record(idb) {
    const run = database(DB, { [STORE]: undefined }, idb && (() => idb));
    return { get: () => run(STORE, 'readonly', (s) => s.get(KEY)), put: (value) => run(STORE, 'readwrite', (s) => s.put(value, KEY)) };
  }

  // [rc4l] The player's folder, none until choose or recall: ready once the browser lets the page use it, and had the wanted files it held last time.
  function folder({ kept = record(), picker = root.showDirectoryPicker && ((o) => root.showDirectoryPicker(o)) } = {}) {
    let handle = null, ready = false, had = [];
    const keep = () => kept.put({ handle, had }).catch(() => {});
    return {
      supported: !!picker,
      get name() { return handle ? handle.name : ''; },
      get ready() { return ready; },
      get had() { return had; },
      // [rc4l] The folder of an earlier visit, if there was one.
      async recall() {
        const last = picker ? await kept.get().catch(() => null) : null;
        if (!last) return;
        const state = await last.handle.queryPermission(ACCESS).catch(() => 'denied');
        if (state === 'denied') return;
        ({ handle, had } = last);
        ready = state === 'granted';
      },
      // [rc4l] Asks the player for one, and says whether they gave it: closing the picker leaves things as they were.
      async choose() {
        const chosen = await picker({ id: 'fua-wads', ...ACCESS }).catch(() => null);
        if (!chosen) return false;
        handle = chosen;
        ready = true;
        had = [];
        await keep();
        return true;
      },
      async allow() {
        ready = (await handle.requestPermission(ACCESS).catch(() => 'denied')) === 'granted';
        return ready;
      },
      // [rc4l] Goes without it until the next visit.
      forget() { handle = null; ready = false; had = []; },
      find: (name) => find(handle, name),
      remember(names) { had = names; return keep(); },
      // [rc4l] A new file at its top, false when one by that name is anywhere in it, since the player's own is never replaced.
      async add(name, data) {
        if ((await find(handle, name.toLowerCase())).length) return false;
        const out = await (await handle.getFileHandle(name, { create: true })).createWritable();
        await out.write(data);
        await out.close();
        return true;
      },
    };
  }

  // [rc4l] The folder as the engine's downloads use it (Module.fuaFolder, zx_pagefolder_web.cpp): copy starts one into the engine's file system and gives its number, and save keeps a finished download.
  function forEngine(given, copies, FS, log) {
    return {
      copy: (name, dest) => copies.start(async (copy) => {
        try {
          const [file] = await given.find(name.toLowerCase());
          const data = file && new Uint8Array(await file.arrayBuffer());
          if (data && !copy.dropped) FS.writeFile(dest, data);
          return data ? COPY.copied : COPY.notThere;
        } catch (e) {
          log(`${name} could not be read from your folder: ${e.message || e}`);
          return COPY.notThere;
        }
      }),
      save(path) {
        const name = path.split('/').pop();
        return given.add(name, FS.readFile(path)).then(
          (added) => { if (added) log(`Saved ${name} to your folder.`); },
          (e) => log(`${name} could not be saved to your folder: ${e.message || e}`));
      },
    };
  }

  const api = { find, fromEntry, record, folder, forEngine };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaFolder = api;
})(typeof window !== 'undefined' ? window : globalThis);
