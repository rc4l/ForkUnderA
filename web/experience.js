// [rc4l] A page made for one experience, which a link opens: the server it plays on, its game and its files are written into the page as JSON (#experience), so it starts straight into that server.
'use strict';

(function (root) {
  // [rc4l] What the page was made for ({ name, connect, iwad, freedoom, files: [{ name, url, size }] }), or null for the ordinary page.
  function read(doc) {
    const el = doc.getElementById('experience');
    return el && JSON.parse(el.textContent);
  }

  // [rc4l] The files to fetch beside the page's own (data.js): all of them, or after a restart only those its arguments still load.
  function filesFor(experience, restartArgs) {
    if (!experience) return [];
    const loads = restartArgs && new Set(restartArgs.map((a) => a.split('/').pop()));
    return experience.files.filter((f) => !loads || loads.has(f.name));
  }

  // [rc4l] The engine's arguments, its files in the order the server loads them, since the two lists have to match.
  function argsFor({ name, connect, iwad, files }) {
    return ['-iwad', iwad, ...(files.length ? ['-file', ...files.map((f) => '/' + f.name)] : []), '-connect', connect, '-joinlink', name];
  }

  const api = { read, filesFor, argsFor };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaExperience = api;
})(typeof window !== 'undefined' ? window : globalThis);
