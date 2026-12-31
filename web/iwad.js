// [rc4l] A page that asks for a commercial game it does not carry: which file to ask the player for, whether the one they give is it, and what the pop-up (iwaddialog.js) says meanwhile.
'use strict';

(function (root) {
  // [rc4l] The expansions, each with the game it plays on top of, which the player needs too.
  const EXPANSIONS = { 'hexdd.wad': { base: 'hexen.wad', why: 'Deathkings of the Dark Citadel plays on top of Hexen, so it needs both.' } };

  const UNREADABLE = 'couldn’t be read.';

  // [rc4l] The IWAD a -iwad names, in lower case and with the .wad the engine would add, or '' for none or one in a folder, which the page put there.
  function bareName(value) {
    const name = (value || '').trim().split(' ')[0].toLowerCase().replace(/^\.?\//, '');
    if (!name || name.includes('/')) return '';
    return /\.[^.]+$/.test(name) ? name : name + '.wad';
  }

  // [rc4l] The first -iwad among args, which is the one the engine takes.
  function iwadOf(args) {
    const at = args.findIndex((a) => a.toLowerCase() === '-iwad');
    return at < 0 ? '' : bareName(args[at + 1]);
  }

  // [rc4l] The IWAD this load asks for: a restart's own, the experience's the page was made for (experience.js), or the address's.
  function askedFor(search, restartArgs, experience) {
    return restartArgs ? iwadOf(restartArgs) : bareName(experience ? experience.iwad : new URLSearchParams(search).get('iwad'));
  }

  // [rc4l] Whether the page lets Freedoom stand in, which ?freedoom=0 forbids and an experience says for itself.
  function freedoomAllowed(search, experience) {
    return experience ? experience.freedoom : new URLSearchParams(search).get('freedoom') !== '0';
  }

  // [rc4l] What the player has to add for the game asked for, or null when the page carries it or it is a free one; standIn is the Freedoom that can play instead, where the page carries that.
  function need(asked, { free, standIns }, carried, freedoom) {
    const has = new Set(carried.map((n) => n.toLowerCase()));
    if (!asked || has.has(asked) || free.includes(asked)) return null;
    const { base, why = '' } = EXPANSIONS[asked] || {};
    const standIn = freedoom ? standIns[asked] : null;
    return { iwad: asked, names: [base, asked].filter((n) => n && !has.has(n)), why, standIn: has.has(standIn) ? standIn : null };
  }

  // [rc4l] Why a file is not the wanted IWAD, or '': one of its listed versions by any name, or any copy by its name where none is listed.
  function problemWith({ name, magic, sum }, wanted, versions) {
    const listed = versions[wanted] || [];
    if (listed.includes(sum)) return '';
    if (magic !== 'IWAD' && magic !== 'PWAD') return 'isn’t a game file.';
    const named = name.toLowerCase() === wanted;
    if (named && !listed.length) return '';
    if (magic === 'PWAD') return 'is a mod, not the game.';
    return named ? 'is an incompatible version.' : 'is a different game.';
  }

  // [rc4l] A file's SHA-256 in lower-case hex, as config/iwadversions.txt lists it.
  async function sha256(data) {
    return [...new Uint8Array(await root.crypto.subtle.digest('SHA-256', data))].map((b) => b.toString(16).padStart(2, '0')).join('');
  }

  // [rc4l] The engine's arguments with the answer's IWAD ahead of them, unless they already start on it.
  function startArgs(args, answer) {
    return !answer || iwadOf(args) === answer.iwad ? args : ['-iwad', answer.iwad, ...args];
  }

  // [rc4l] A phone or tablet with nothing but its screen to play with, which the game has no controls for.
  function touchOnly(nav, matches) {
    return nav.maxTouchPoints > 0 && !matches('(any-pointer: fine)');
  }

  // [rc4l] What a phone's browser with no WebGPU is told, or null for one with WebGPU or whose own error says enough.
  function cannotRun({ gpu, userAgent, maxTouchPoints }) {
    if (gpu) return null;
    if (/Android/.test(userAgent) && /Firefox\//.test(userAgent)) return { title: 'Open this page in Chrome', text: 'Firefox on Android can’t run the game yet.' };
    const pad = /iPad/.test(userAgent) || (/Macintosh/.test(userAgent) && maxTouchPoints > 1);
    if (!pad && !/iPhone|iPod/.test(userAgent)) return null;
    const [device, system] = pad ? ['iPad', 'iPadOS 26'] : ['iPhone', 'iOS 26'];
    return { title: `Update to ${system} to play`, text: `Every browser on this ${device} needs it to run the game. Or open the page on a computer.` };
  }

  // [rc4l] The pop-up's state for what is wanted (need's answer): files taken are checked against versions, kept in store for the next visit, or found in folder (folder.js), and takeIni says whether one was the player's settings instead (ini.js); view() says what to show, and watch is told of every change to it.
  function asker({ wanted, versions, store, folder, touch = false, takeIni = async () => false }) {
    const { names, standIn, why, iwad } = wanted;
    const got = new Map();
    let over = false, saved = true, problem = null;
    let onChange = () => {}, finish;
    const answered = new Promise((resolve) => { finish = resolve; });

    const missing = () => names.filter((n) => !got.has(n));
    const ready = () => missing().length === 0;
    // [rc4l] A folder that held every missing file last time, which the browser wants asked about again before the page may look.
    const promised = () => !ready() && folder.name && !folder.ready && missing().every((n) => folder.had.includes(n));
    const answer = () => ({ iwad, files: names.map((name) => ({ name, data: got.get(name).data })) });

    // [rc4l] The wanted IWAD a file is, or why it is none of them; only an IWAD is read whole, to be summed.
    async function judge(file) {
      const magic = await file.slice(0, 4).text();
      const data = magic === 'IWAD' || magic === 'PWAD' ? await file.arrayBuffer() : null;
      const sum = magic === 'IWAD' ? await sha256(data) : '';
      const problems = names.map((n) => problemWith({ name: file.name, magic, sum }, n, versions));
      const at = problems.indexOf('');
      if (at >= 0) return { name: names[at], data };
      return { problem: problems[Math.max(0, names.indexOf(file.name.toLowerCase()))] };
    }

    // [rc4l] Takes each file that is a wanted one, and gives the first one's problem when none is.
    async function consider(files, from) {
      let first = null, any = false;
      for (const file of files) {
        const { name, data, problem: wrong } = await judge(file).catch(() => ({ problem: UNREADABLE }));
        if (!name) { first = first || { name: file.name, text: wrong }; continue; }
        if (any && got.has(name)) continue;
        any = true;
        got.set(name, { label: file.name, data, from });
        if (from === 'file') await store.put({ name, data, iwad: true }).catch(() => { saved = false; });
      }
      return any ? null : first;
    }

    const lacks = (name) => ({ name, text: `has no ${missing().join(' or ')} in it.` });

    // [rc4l] Looks in a folder for every file still missing, and gives what was wrong when there is still one.
    async function search(find, name, from) {
      let wrong = null;
      for (const n of missing()) wrong = (await consider(await find(n), from)) || wrong;
      return ready() ? null : wrong || lacks(name);
    }

    async function lookInFolder() {
      const wrong = await search((n) => folder.find(n), folder.name, 'folder');
      await folder.remember(names.filter((n) => got.has(n) && got.get(n).from === 'folder'));
      return wrong;
    }

    // [rc4l] What earlier visits left, before anything is shown: the answer when it is all there, or null.
    async function settle() {
      for (const name of names) {
        const kept = await store.get(name).catch(() => null);
        if (!kept) continue;
        const sum = await sha256(kept.data);
        const magic = new TextDecoder().decode(new Uint8Array(kept.data, 0, Math.min(4, kept.data.byteLength)));
        if (!problemWith({ name, magic, sum }, name, versions)) got.set(name, { label: name, data: kept.data, from: 'store' });
      }
      if (!ready() && folder.ready) await lookInFolder();
      return ready() ? answer() : null;
    }

    async function withoutInis(files) {
      const rest = [];
      for (const f of files) if (!(await takeIni(f))) rest.push(f);
      return rest;
    }

    async function take(files) {
      problem = await consider(await withoutInis(files), 'file');
      onChange();
    }

    // [rc4l] What was dropped, files and folders alike (folder.js's entries): a folder is only looked through, not kept.
    async function drop(entries, find) {
      over = false;
      const given = [];
      let wrong = null;
      for (const e of entries) {
        if (e.kind === 'file') await e.getFile().then((f) => given.push(f), () => { wrong = { name: e.name, text: UNREADABLE }; });
        else wrong = (await search((n) => find(e, n), e.name, 'file')) || wrong;
      }
      const bad = await consider(await withoutInis(given), 'file');
      problem = ready() ? null : bad || wrong;
      onChange();
    }

    function dragging(on) {
      if (on === over) return;
      over = on;
      onChange();
    }

    async function chooseFolder() {
      if (!(await folder.choose())) return;
      for (const [name, file] of got) if (file.from === 'folder') got.delete(name);
      problem = await lookInFolder();
      onChange();
    }

    // [rc4l] What the page would start on as things stand, or null while it could not.
    const soFar = () => (ready() ? answer() : standIn ? { iwad: standIn, files: [] } : null);

    // [rc4l] The one button. The browser is first asked about a folder the pop-up shows, and a green button whose folder turns out not to have the file stays on the pop-up.
    async function play() {
      const green = promised();
      if (!ready() && folder.name && !folder.ready) {
        const allowed = await folder.allow();
        problem = allowed && green ? await lookInFolder() : null;
        if (!allowed) folder.forget();
      }
      if (ready() || (!green && standIn)) finish(soFar());
      else onChange();
    }

    // [rc4l] The middle of the pop-up: a file being dragged, the file or folder given, or where to put one.
    function zone() {
      if (names.length > 1) return { kind: 'list', items: names.map((name) => ({ name, added: got.has(name) })) };
      const [name] = names, file = got.get(name), title = folder.name + ' folder';
      if (over) return { kind: 'over', title: `Drag ${name} here` };
      if (file && file.from === 'folder') return { kind: 'folder', done: true, title, text: `${name} is in it. Downloads will be saved here too.`, buttons: ['another-folder'] };
      if (file) return { kind: 'added', done: true, title: file.label + ' added', buttons: ['another-file'] };
      if (promised()) return { kind: 'folder', done: true, title, text: 'Your browser may ask to open it again.', buttons: ['another-folder'] };
      if (folder.name) return { kind: 'folder', title, text: folder.ready ? 'Your other WADs still work. Downloads go here too.' : 'Your browser may ask to open it again.', buttons: ['file', 'another-folder'] };
      if (touch) return { kind: 'touch', buttons: ['file'] };
      return { kind: 'drop', title: `Drag ${name} here`, buttons: folder.supported ? ['file', 'folder'] : ['file'] };
    }

    function view() {
      const [name] = names;
      const together = touch ? '' : ' Drag them in together or one at a time.';
      const green = ready() || promised();
      const unsaved = !saved && ready();
      const title = names.length > 1 ? 'This game needs two files' : standIn ? `This game recommends ${name}` : `This game needs ${name}`;
      const text = names.length > 1 ? why + together
        : promised() ? ''
          : standIn ? 'If you don’t have it, or yours is an incompatible version, we’ll use Freedoom.' : 'Add your copy to play.';
      const middle = zone();
      let notice = problem || (unsaved ? { name: '', text: 'This browser wouldn’t save your file, so it’ll ask again next time.' } : null);
      if (problem && middle.kind === 'folder' && problem.name === folder.name) notice = { ...problem, text: `${problem.text} ${middle.text}` };
      return { title, text, notice, zone: middle, over, play: green ? 'ready' : standIn ? 'freedoom' : 'wait' };
    }

    return { settle, watch: (f) => { onChange = f; }, take, drop, dragging, chooseFolder, play, view, soFar, answered };
  }

  const api = { bareName, askedFor, freedoomAllowed, need, problemWith, sha256, startArgs, touchOnly, cannotRun, asker };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaIwad = api;
})(typeof window !== 'undefined' ? window : globalThis);
