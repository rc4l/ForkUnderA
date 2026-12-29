// [rc4l] The pop-up behind "Upload an ini" (ini.js decides what it shows), and where files dropped on the page go: here, unless the pop-up asking for a game is up.
'use strict';

(function (root) {
  const { el, icon, iconButton, showIcon, given } = root.FuaElements;

  // [rc4l] One kept file, drawn again in place, so the list keeps its scroll and a name being typed its caret.
  function row(id, pop) {
    const name = el('strong'), where = el('span'), path = el('span', { class: 'path' }), when = el('span');
    const pick = el('button', { type: 'button', class: 'columns', onclick: () => pop.pick(id) }, el('i'), name, el('span', {}, where, path), when);
    const rename = iconButton('rename', 20, '', () => pop.edit(id)), download = iconButton('download', 20, '', () => pop.download(id));
    const input = el('input', { type: 'text', 'aria-label': 'New name', oninput: () => pop.type(input.value), onkeydown: (e) => { if (e.key === 'Enter' && !e.isComposing && input.value.trim()) pop.save(); } });
    const save = iconButton('tick', 27, 'Save', pop.save);
    const naming = el('div', { class: 'naming', hidden: true }, input, el('span', {}, '.ini'), save, iconButton('cross', 16, 'Cancel', pop.cancel));
    const box = el('div', { class: 'row' }, el('div', { class: 'line' }, pick, rename, download), naming);
    function draw(r, saves) {
      box.classList.toggle('on', r.on);
      pick.setAttribute('aria-pressed', r.on);
      name.textContent = r.name;
      where.textContent = r.where;
      path.textContent = r.path;
      when.textContent = r.when;
      showIcon(rename, 'rename', 20, 'Rename ' + r.name);
      showIcon(download, r.downloaded ? 'tick' : 'download', 20, (r.downloaded ? 'Downloaded ' : 'Download ') + r.name);
      if (r.editing) showIcon(save, saves === 'save' ? 'tick' : 'trash', saves === 'save' ? 27 : 25, { save: 'Save', delete: 'Delete ' + r.name, kept: 'In use, so it can’t be deleted' }[saves]);
      save.disabled = saves === 'kept';
      if (r.editing === !naming.hidden) return;
      naming.hidden = !r.editing;
      if (r.editing) { input.value = r.stem; input.focus(); input.select(); } else if (r.on) pick.focus({ preventScroll: true });
    }
    return { box, draw };
  }

  // [rc4l] box is the pop-up over the page's main part and link what opens it. dropsTo gives the page's drops to another pop-up while this one is closed, as { dragging(on), drop(entries) }, and closed settles once this one is out of the way.
  function begin({ box, link, canvas, settings, restart, saveFile }) {
    const pop = root.FuaIni.chooser({ settings, restart, saveFile });
    const part = (name) => box.querySelector(name);
    const panel = part('section'), list = part('.files'), end = part('.end'), place = part('.place'), use = part('.use');
    const rows = new Map();
    let opening = false, other = null, waiting = [], slot = '';

    const input = el('input', { type: 'file', hidden: true, onchange: () => { const files = [...input.files]; input.value = ''; if (files.length) pop.take(files); } });
    const drop = () => [icon('file', 28), el('strong', {}, 'Drag an ini here')];
    const PLACE = {
      empty: () => el('div', { class: 'add' }, ...drop(), el('button', { type: 'button', class: 'main', onclick: () => input.click() }, 'Choose file')),
      over: () => el('div', { class: 'add over' }, ...drop()),
      added: (s) => given(s, pop.clear),
      bad: (s) => given(s, pop.clear),
    };

    // [rc4l] More rows each time the end of the list comes near, asked anew after each lot, since a tall list may still show it.
    const near = new IntersectionObserver((seen) => { if (seen.some((s) => s.isIntersecting)) pop.more(); }, { root: list, rootMargin: '0px 0px 300px 0px' });

    pop.watch(() => {
      const v = pop.view(), before = rows.size;
      part('.recent').hidden = part('.or').hidden = !v.rows.length;
      for (const [id, { box: gone }] of rows) if (!v.rows.some((r) => r.id === id)) { gone.remove(); rows.delete(id); }
      v.rows.forEach((r, i) => {
        if (!rows.has(r.id)) rows.set(r.id, row(r.id, pop));
        const { box: at, draw } = rows.get(r.id);
        if (list.children[i] !== at) list.insertBefore(at, list.children[i]);
        draw(r, v.save);
      });
      end.hidden = !v.more;
      if (v.more && rows.size !== before) { near.unobserve(end); near.observe(end); }
      if (slot !== JSON.stringify(v.slot)) place.replaceChildren(PLACE[v.slot.kind](v.slot));
      slot = JSON.stringify(v.slot);
      use.textContent = v.playing ? 'Restart with this ini' : 'Use this ini';
      use.disabled = !v.ready;
      box.classList.toggle('playing', v.playing);
      document.body.classList.toggle('dropping', v.slot.kind === 'over');
      // [rc4l] What was pressed may be gone, and keys from nowhere are the game's.
      if (!box.hidden && !box.contains(document.activeElement)) panel.focus({ preventScroll: true });
    });

    const behind = (inert) => { for (const e of box.parentElement.children) if (e !== box) e.inert = inert; };

    async function open() {
      if (opening || !box.hidden) return;
      opening = true;
      await pop.open();
      opening = false;
      if (document.fullscreenElement) document.exitFullscreen();
      if (document.pointerLockElement) document.exitPointerLock();
      behind(true);
      box.hidden = false;
      list.scrollTop = 0;
      panel.focus({ preventScroll: true });
    }

    function close() {
      box.hidden = true;
      behind(false);
      (settings.begun ? canvas : link).focus({ preventScroll: true });
      for (const done of waiting.splice(0)) done();
    }

    panel.append(input);
    link.addEventListener('click', open);
    part('.close').addEventListener('click', close);
    // [rc4l] A page already playing keeps the pop-up up until it has reloaded.
    use.addEventListener('click', async () => { if (await pop.use() && !settings.begun) close(); });
    // [rc4l] The game takes every key pressed on the page and stops it from typing; one let go still reaches it, so none stays held.
    for (const type of ['keydown', 'keypress']) box.addEventListener(type, (e) => e.stopPropagation());

    // [rc4l] The whole page takes a drop, since a file let go anywhere else would replace it.
    const holdsFiles = (e) => [...e.dataTransfer.types].includes('Files');
    const elsewhere = () => other && box.hidden && !opening;
    window.addEventListener('dragover', (e) => {
      if (!holdsFiles(e)) return;
      e.preventDefault();
      if (elsewhere()) { other.dragging(true); return; }
      open();
      pop.dragging(true);
    });
    window.addEventListener('dragleave', (e) => { if (!e.relatedTarget) (elsewhere() ? other : pop).dragging(false); });
    window.addEventListener('drop', async (e) => {
      if (!holdsFiles(e)) return;
      e.preventDefault();
      const entries = [...e.dataTransfer.items].map((i) => i.webkitGetAsEntry()).filter(Boolean).map(root.FuaFolder.fromEntry);
      if (elsewhere()) other.drop(entries);
      else pop.take(await Promise.all(entries.map((entry) => (entry.kind === 'file' ? entry.getFile().catch(() => entry) : entry))));
    });

    return { dropsTo: (to) => { other = to; }, closed: () => (box.hidden ? Promise.resolve() : new Promise((done) => waiting.push(done))) };
  }

  root.FuaIniDialog = { begin };
})(window);
