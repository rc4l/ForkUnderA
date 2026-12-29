// [rc4l] A page made for one experience, which a link opens: the server it plays on, its game and its files are written into the page as JSON (#experience), so it starts straight into that server.
'use strict';

(function (root) {
  // [rc4l] A path as only its file's name, in lower case, since the engine holds a file by the path it found.
  const bare = (path) => path.split('/').pop().toLowerCase();

  // [rc4l] What follows every option of that name, up to the next option or command.
  function given(args, option) {
    const values = [];
    let on = false;
    for (const a of args) {
      if (/^[-+]/.test(a)) on = a.toLowerCase() === option;
      else if (on) values.push(a);
    }
    return values;
  }

  // [rc4l] What the page was made for ({ name, connect, iwad, freedoom, files: [{ name, url, size }], ini: { id, text } }), or null for the ordinary page. Its IWAD is one of the files when the link brings that too, and ini is the settings it starts on, if it has its own.
  function read(doc) {
    const el = doc.getElementById('experience');
    return el && JSON.parse(el.textContent);
  }

  // [rc4l] The files to fetch beside the page's own (data.js): all of them, or after a restart only those its arguments still load.
  function filesFor(experience, restartArgs) {
    if (!experience) return [];
    const loads = restartArgs && new Set(restartArgs.map(bare));
    return experience.files.filter((f) => !loads || loads.has(bare(f.name)));
  }

  // [rc4l] Whether the page still plays what it was made for: a restart can be onto another server's game or files.
  function stays(experience, restartArgs) {
    if (!experience || !restartArgs) return !!experience;
    const named = (args, option) => given(args, option).map(bare);
    const held = named(restartArgs, '-file'), own = named(argsFor(experience), '-file');
    return named(restartArgs, '-iwad').includes(bare(experience.iwad)) && held.length === own.length && own.every((name) => held.includes(name));
  }

  // [rc4l] The engine's arguments, its files in the order the server loads them, since the two lists have to match.
  function argsFor({ name, connect, iwad, files }) {
    const mods = files.filter((f) => bare(f.name) !== bare(iwad));
    return ['-iwad', iwad, ...(mods.length ? ['-file', ...mods.map((f) => '/' + f.name)] : []), '-connect', connect, '-joinlink', name];
  }

  const api = { bare, given, read, filesFor, stays, argsFor };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaExperience = api;
})(typeof window !== 'undefined' ? window : globalThis);
