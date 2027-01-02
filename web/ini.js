// [rc4l] The player's settings files: every one they have used is kept in this browser, and each link points at the one it plays on, so two links share a file or not and changing it never writes over another. The pop-up over them is inidialog.js.
'use strict';

(function (root) {
  const { database } = typeof require === 'function' ? require('./db.js') : root.FuaDb;
  const { fromBytes, toBytes, kind } = typeof require === 'function' ? require('./iniformat.js') : root.FuaIniFormat;

  // [rc4l] The link of every page without a starting ini, which therefore share one file.
  const SHARED = 'shared';
  // [rc4l] Set once the file an earlier build kept in the home has been taken in, so deleting it here lasts.
  const TAKEN_IN = 'taken-in';
  const OWN = 'forkundera.ini';
  // [rc4l] Where the engine is told its settings are (-config), outside the home: a tab stores the home as it has it, which deletes the files another tab has added.
  const DIR = '/ini', PATH = DIR + '/' + OWN;
  // [Doruk-Aksoy] Has the engine import that file when another program, or Windows, wrote it (features/config-import).
  const IMPORT = '-fua_importconfig';
  // [rc4l] The largest file read as an ini, far over any real one, so a WAD dropped here isn't read whole.
  const LIMIT = 4 << 20;
  // [rc4l] How many rows the pop-up draws at a time.
  const BATCH = 20;

  // [rc4l] The kept files: a record each ({ id, name, from, where, path, when, comes }), which the list reads without the texts, and which one each link is on.
  function shelf(run = database('fua-inis', { list: { keyPath: 'id' }, texts: undefined, links: undefined })) {
    return {
      list: () => run('list', 'readonly', (s) => s.getAll()),
      text: (id) => run('texts', 'readonly', (s) => s.get(id)),
      linked: (link) => run('links', 'readonly', (s) => s.get(link)),
      link: (link, id) => run('links', 'readwrite', (s) => (id ? s.put(id, link) : s.delete(link))),
      // [rc4l] Changes what a record says and leaves the rest, since another tab may have renamed it; a file deleted while a tab plays on it is kept again.
      keep: (record, text) => run(['list', 'texts'], 'readwrite', (list, texts) => {
        const had = list.get(record.id);
        had.onsuccess = () => list.put({ name: OWN, from: 'forkundera', ...had.result, ...record });
        if (text !== undefined) texts.put(text, record.id);
      }),
      remove: (id) => run(['list', 'texts'], 'readwrite', (list, texts) => { list.delete(id); texts.delete(id); }),
    };
  }

  // [rc4l] What a page is for its settings: its link, the ini that starts it, and how the list names it. here is whether it still plays the experience it was made for (experience.js).
  function linkOf(made, here, path) {
    const starts = here && made.ini ? made.ini : null;
    return { key: starts ? starts.id : SHARED, starts, where: here ? made.name : 'ForkUnderA', path };
  }

  // [rc4l] The settings this page plays on. prepare finds or makes the link's file once the home is read, begin hands it to the engine, and keep stores what the engine wrote.
  function settings({ link, store = shelf(), log = () => {}, now = Date.now, newId = () => root.crypto.randomUUID() }) {
    // [rc4l] The file this page is on, the text last stored for it, what to start on if the browser gives none back, and the file a player chose before the engine started.
    let id = null, last = null, begun = false, spare = '', chosen = null, told = false;
    let onChange = () => {}, prepared;
    const ready = new Promise((resolve) => { prepared = resolve; });
    const here = () => ({ where: link.where, path: link.path, when: now() });

    async function kept(key) {
      const at = await store.linked(key);
      const text = at && await store.text(at);
      return text === undefined ? null : { id: at, text };
    }

    async function add(key, record, text) {
      const made = { id: newId(), text };
      await store.keep({ id: made.id, ...here(), ...record }, text);
      await store.link(key, made.id);
      return made;
    }

    // [rc4l] old is the settings file an earlier build left in the home, or ''. A first visit to a link with a starting ini gets the shared settings with that ini on top.
    async function prepare(old) {
      const { starts } = link;
      spare = old + (starts ? '\n' + starts.text : '');
      try {
        let shared = await kept(SHARED);
        if (!shared && old && !(await store.linked(TAKEN_IN))) shared = await add(SHARED, starts ? { where: 'ForkUnderA', path: '' } : {}, old);
        if (old) await store.link(TAKEN_IN, 'yes');
        const file = !starts ? shared : await kept(link.key) || await add(link.key, { name: starts.id.split('/').pop(), comes: link.where }, (shared ? shared.text : '') + '\n' + starts.text);
        if (file) id = file.id;
        else spare = '';
      } catch (e) { log('Your settings files could not be read: ' + (e.message || e)); }
      prepared();
    }

    async function begin(FS) {
      await ready;
      begun = true;
      if (chosen) {
        id = chosen.id;
        await store.link(link.key, id).catch(() => {});
      }
      const text = (id && await store.text(id).catch(() => null)) || spare;
      FS.mkdirTree(DIR);
      if (text) FS.writeFile(PATH, toBytes(text));
      last = text;
      if (id) await store.keep({ id, ...here() }).catch(() => {});
    }

    // [rc4l] Stored only when it changed, so a tab left open doesn't put old settings back; a player new to the page gets their first file here.
    async function keep(FS) {
      if (!begun || !FS.analyzePath(PATH).exists) return;
      const text = fromBytes(FS.readFile(PATH));
      if (text === last) return;
      last = text;
      const first = !id;
      if (first) id = newId();
      try {
        await store.keep({ id, ...here() }, text);
        if (first) await store.link(link.key, id);
      } catch (e) {
        last = null;
        if (!told) log('Your settings could not be stored: ' + (e.message || e));
        told = true;
      }
    }

    // [rc4l] A file the player gave, as { name, from, text } ready for the engine, or null for anything but one of the four.
    async function read(file) {
      if (file.size > LIMIT) return null;
      const text = fromBytes(new Uint8Array(await file.arrayBuffer())), from = kind(text);
      return from ? { name: file.name, from, text } : null;
    }

    // [rc4l] Puts this link on a file, one kept or one just read, which is kept too. The engine takes it up when it starts, so a page already playing has to start again.
    async function use(file) {
      const next = file.id || newId();
      await store.keep(file.id ? { id: next, ...here() } : { id: next, name: file.name, from: file.from, ...here() }, file.text);
      if (begun) {
        if (id) await store.keep({ id, when: now() });
        await store.link(link.key, next);
        return;
      }
      chosen = next === id ? null : { id: next, name: file.name, from: file.from };
      onChange();
    }

    // [rc4l] Uses a file given to the pop-up asking for a game, when it is one of the player's settings.
    async function take(file) {
      try {
        const ini = await read(file);
        if (ini) await use(ini);
        return !!ini;
      } catch { return false; }
    }

    async function rename(at, name) {
      await store.keep({ id: at, name });
      if (chosen && chosen.id === at) chosen.name = name;
      onChange();
    }

    // [rc4l] Every kept file, the one in use first and then the latest used.
    async function list() {
      const all = await store.list();
      const on = chosen && !begun ? chosen.id : id || await store.linked(link.key);
      for (const r of all) r.inUse = r.id === on;
      return all.sort((a, b) => b.inUse - a.inUse || b.when - a.when);
    }

    return {
      prepare, begin, keep, read, use, take, rename, list,
      text: (at) => store.text(at),
      remove: (at) => store.remove(at),
      // [rc4l] The file chosen before the engine started, for the IWAD pop-up to show and undo.
      get chosen() { return chosen; },
      undo() { chosen = null; onChange(); },
      get begun() { return begun; },
      watch: (f) => { onChange = f; },
    };
  }

  // [rc4l] The engine's arguments with its settings at PATH, in place of any a restart held.
  function startArgs(args) {
    const at = args.indexOf('-config');
    return [...(at < 0 ? args : [...args.slice(0, at), ...args.slice(at + 2)]).filter((a) => a !== IMPORT), '-config', PATH, IMPORT];
  }

  const stem = (name) => name.replace(/\.ini$/i, '');

  // [rc4l] When a file was last used, as a player reads it; two in one day differ by their time.
  function whenText(when, now) {
    const at = new Date(when), today = new Date(now);
    const time = at.toLocaleTimeString('en-US', { hour: 'numeric', minute: '2-digit' });
    const days = Math.round((new Date(today).setHours(0, 0, 0, 0) - new Date(at).setHours(0, 0, 0, 0)) / 864e5);
    const day = days === 0 ? 'Today' : days === 1 ? 'Yesterday' : at.toLocaleDateString('en-US', { month: 'short', day: 'numeric', ...(at.getFullYear() === today.getFullYear() ? {} : { year: 'numeric' }) });
    return `${day}, ${time}`;
  }

  // [rc4l] The pop-up's state over settings: view() says what to show, and watch is told of every change to it. restart starts the engine again, for a file chosen while it runs.
  function chooser({ settings: files, restart, saveFile, now = Date.now, wait = setTimeout, cancel = clearTimeout }) {
    let list = [], picked = '', added = null, bad = null, over = false, editing = '', draft = '', drawn = BATCH, got = '', tick = 0, busy = false;
    let onChange = () => {};
    const inUse = (id) => list.some((r) => r.id === id && r.inUse);
    const byId = (id) => list.find((r) => r.id === id);
    const still = () => { editing = ''; draft = ''; };
    const reload = async () => { list = await files.list().catch(() => []); };

    async function open() {
      picked = ''; added = null; bad = null; over = false; drawn = BATCH;
      still();
      await reload();
      onChange();
    }

    function pick(id) {
      picked = id; added = null; bad = null;
      still();
      onChange();
    }

    async function take(given) {
      over = false;
      for (const file of given) {
        const ini = await files.read(file).catch(() => null);
        added = ini;
        bad = ini ? null : { name: file.name, text: 'Not an ini we can use' };
      }
      picked = '';
      still();
      onChange();
    }

    // [rc4l] The pencil picks its row too, so what is being renamed is what the button will use.
    function edit(id) {
      picked = id; added = null; bad = null;
      editing = id;
      draft = stem(byId(id).name);
      onChange();
    }

    async function rename() {
      const row = byId(editing), name = stem(draft.trim()).trim() + '.ini';
      still();
      if (name !== row.name) await files.rename(row.id, name).catch(() => {});
      await reload();
      onChange();
    }

    // [rc4l] The tick, or with the name wiped the trash in its place, which deletes the file unless it's the one in use.
    async function save() {
      if (draft.trim()) return rename();
      if (inUse(editing)) return;
      const gone = editing;
      still();
      picked = '';
      await files.remove(gone).catch(() => {});
      await reload();
      onChange();
    }

    async function download(id) {
      const text = await files.text(id).catch(() => null);
      if (!text) return;
      saveFile(new Blob([toBytes(text)], { type: 'text/plain' }), byId(id).name);
      got = id;
      cancel(tick);
      tick = wait(() => { got = ''; onChange(); }, 1600);
      onChange();
    }

    const ready = () => !busy && (!!added || (!!picked && !inUse(picked)));

    // [rc4l] The one button: whether the pop-up is done with. A name still being typed is saved first.
    async function use() {
      if (!ready()) return false;
      busy = true;
      onChange();
      if (editing && draft.trim()) await rename();
      try { await files.use(added || byId(picked)); } catch {
        busy = false;
        bad = { name: (added || byId(picked)).name, text: 'This browser wouldn’t save it' };
        added = null; picked = '';
        onChange();
        return false;
      }
      if (files.begun) restart();
      else busy = false;
      return true;
    }

    function view() {
      const on = added ? '' : picked || (list.find((r) => r.inUse) || {}).id;
      return {
        rows: list.slice(0, drawn).map((r) => ({
          id: r.id, name: r.name, stem: stem(r.name), path: r.path, on: r.id === on, editing: r.id === editing, downloaded: r.id === got,
          where: r.comes ? 'Comes with ' + r.comes : r.where, when: r.inUse ? 'In use' : whenText(r.when, now()),
        })),
        more: list.length > drawn,
        slot: over ? { kind: 'over' } : added ? { kind: 'added', name: added.name, from: added.from } : bad ? { kind: 'bad', ...bad } : { kind: 'empty' },
        save: draft.trim() ? 'save' : inUse(editing) ? 'kept' : 'delete',
        ready: ready(), playing: files.begun,
      };
    }

    return {
      open, pick, take, edit, save, download, use, view,
      watch: (f) => { onChange = f; },
      dragging: (on) => { if (on !== over) { over = on; onChange(); } },
      clear: () => { added = null; bad = null; onChange(); },
      type: (text) => { draft = text; onChange(); },
      cancel: () => { still(); onChange(); },
      more: () => { drawn += BATCH; onChange(); },
    };
  }

  const api = { SHARED, PATH, shelf, linkOf, settings, startArgs, whenText, chooser };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaIni = api;
})(typeof window !== 'undefined' ? window : globalThis);
