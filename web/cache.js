// [rc4l] The IWAD and files the game is started on, which the page holds in memory, for the player to save (cachedialog.js draws them): one still on its way is saved once it is here.
'use strict';

(function (root) {
  const { bare, given } = typeof require === 'function' ? require('./experience.js') : root.FuaExperience;
  const { bareName } = typeof require === 'function' ? require('./iwad.js') : root.FuaIwad;
  // [rc4l] The game the page carries, which the engine starts on when nothing names another.
  const CARRIED = 'freedoom2.wad';
  // [rc4l] Between two saves, since a browser can drop a download that starts on top of another.
  const GAP_MS = 300;

  // [rc4l] What can name a file in the page's address, as the engine takes its arguments from it (features/web).
  const FROM_QUERY = { iwad: (v) => ['-iwad', v], file: (v) => ['-file', ...v.split(',')], args: (v) => v.split(' ') };
  const queryArgs = (search) => [...new URLSearchParams(search)].flatMap(([key, value]) => (value && Object.hasOwn(FROM_QUERY, key) ? FROM_QUERY[key](value).filter(Boolean) : []));

  // [rc4l] Every file the engine starts on, as { at, data }, its IWAD first: answer is iwad.js's, whose files the page holds before the engine does.
  function wanted(args, answer) {
    const [named] = given(args, '-iwad');
    const iwads = answer && answer.files.length ? answer.files.map(({ name, data }) => ({ at: name, data }))
      : [{ at: answer ? answer.iwad : named ? bareName(named) || named : CARRIED }];
    const all = [...iwads, ...given(args, '-file').map((at) => ({ at }))];
    return all.filter(({ at }, i) => all.findIndex((other) => bare(other.at) === bare(at)) === i);
  }

  // [rc4l] The engine's file system, once there is one: a file by its path, or at the root by its name in any case.
  function disk(fileSystem) {
    return {
      find(at) {
        const FS = fileSystem();
        if (!FS) return null;
        const exact = '/' + at.replace(/^\.?\//, '');
        const name = FS.analyzePath(exact).exists ? '' : FS.readdir('/').find((n) => n.toLowerCase() === bare(at));
        const path = name ? '/' + name : exact;
        return name === undefined ? null : { path, size: FS.stat(path).size };
      },
      read: (path) => fileSystem().readFile(path),
    };
  }

  function sizeText(bytes) {
    return bytes >= 1e6 ? (bytes / 1e6).toFixed(1) + ' MB' : Math.max(1, Math.round(bytes / 1e3)) + ' KB';
  }

  // [rc4l] The pop-up's state: view() says what to show, and watch is told of every change to it. list gives wanted()'s files, on is disk(), and saveFile hands the player one.
  function cache({ list, on, saveFile, log, wait = setTimeout }) {
    const asked = new Set(), saved = new Set();
    let coming = null, busy = false, onChange = () => {};

    // [rc4l] Every file with how much of it is here, and read when that is all of it; one the page neither has nor fetches is left out.
    function files() {
      return list().flatMap(({ at, data }) => {
        const key = bare(at), here = on.find(at);
        if (here) return [{ key, name: here.path.split('/').pop(), size: here.size, part: 1, read: () => on.read(here.path) }];
        if (data) return [{ key, name: at, size: data.byteLength, part: 1, read: () => data }];
        const next = (coming || []).find((f) => f.name.toLowerCase() === key);
        if (next) return [{ key, name: next.name, size: next.size, part: next.at / next.size }];
        return coming ? [] : [{ key, name: at.split('/').pop(), size: 0, part: 0 }];
      });
    }

    function save() {
      if (busy) return;
      const next = files().find((f) => f.read && asked.has(f.key) && !saved.has(f.key));
      if (!next) return;
      busy = true;
      try {
        saveFile(new Blob([next.read()], { type: 'application/octet-stream' }), next.name);
        saved.add(next.key);
      } catch (e) {
        asked.delete(next.key);
        log(`${next.name} could not be saved: ${e.message || e}`);
      }
      wait(() => { busy = false; save(); }, GAP_MS);
      onChange();
    }

    function ask(keys) {
      for (const key of keys) { asked.add(key); saved.delete(key); }
      onChange();
      save();
    }

    function view() {
      const all = files(), known = all.length && all.every((f) => f.size);
      return {
        rows: all.map(({ key, name, size, part, read }) => ({
          id: key, name, part, size: size ? sizeText(size) : '',
          state: saved.has(key) ? 'saved' : asked.has(key) ? 'asked' : read ? 'here' : 'coming',
        })),
        total: known ? sizeText(all.reduce((n, f) => n + f.size, 0)) : '',
        ready: all.some((f) => !asked.has(f.key)),
      };
    }

    return {
      view, ask,
      all: () => ask(files().map((f) => f.key).filter((key) => !asked.has(key))),
      // [rc4l] Opened anew, what was saved can be again, and what is still on its way stays asked for.
      open() { for (const key of saved) asked.delete(key); saved.clear(); onChange(); },
      // [rc4l] The page's downloads as data.js follows them, then every step of one, and anything that has come to be here.
      coming(downloads) { coming = downloads; onChange(); },
      step: () => onChange(),
      arrived() { onChange(); save(); },
      watch: (f) => { onChange = f; },
    };
  }

  const api = { queryArgs, wanted, disk, sizeText, cache };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaCache = api;
})(typeof window !== 'undefined' ? window : globalThis);
