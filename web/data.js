// [rc4l] The files the engine starts with (its pk3s and Freedoom), fetched from the page's data folder and written at the file system's root, where it looks first.
'use strict';

(function (root) {
  // [rc4l] Every file data/files.json lists, and more ({ name, size, url }), each with how much of it is here (at).
  async function listed({ fetch = (url) => root.fetch(url), more = [] } = {}) {
    return [...await (await fetch('data/files.json')).json(), ...more].map((f) => ({ ...f, at: 0 }));
  }

  // [rc4l] The files of listed(), read in pieces so onProgress(name, fraction) can follow the whole download, and onFile told of each one written.
  async function fetchAll({ FS, files, fetch = (url) => root.fetch(url), onProgress = () => {}, onFile = () => {} }) {
    const list = await files;
    const total = list.reduce((n, f) => n + f.size, 0) || 1;
    let done = 0;
    for (const f of list) {
      const res = await fetch(f.url || 'data/' + f.name);
      if (!res.ok) throw new Error('Could not fetch ' + f.name + ' (' + res.status + ')');
      const reader = res.body.getReader();
      const bytes = new Uint8Array(f.size);
      for (;;) {
        const { done: end, value } = await reader.read();
        if (end) break;
        bytes.set(value, f.at);
        f.at += value.length;
        done += value.length;
        onProgress(f.name, done / total);
      }
      FS.writeFile('/' + f.name, bytes.subarray(0, f.at));
      onFile(f.name);
    }
  }

  const api = { listed, fetchAll };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaData = api;
})(typeof window !== 'undefined' ? window : globalThis);
