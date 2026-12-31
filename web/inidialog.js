// [rc4l] The pop-up behind "Upload an ini" (ini.js decides what it shows), and where files dropped on the page go: here, unless the pop-up asking for a game is up.
'use strict';

(function (root) {
  const { el, icon, iconButton, showIcon, given, rowsOf } = root.FuaElements;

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

  // [rc4l] box is the pop-up over the page's main part and link what opens it. dropsTo gives the page's drops to another pop-up while this one is closed, as { dragging(on), drop(entries) }.
  function begin({ box, link, canvas, settings, restart, saveFile }) {
    const pop = root.FuaIni.chooser({ settings, restart, saveFile });
    const part = (name) => box.querySelector(name);
    const list = part('.files'), end = part('.end'), place = part('.place'), use = part('.use');
    const rows = rowsOf(list, (id) => row(id, pop));
    const shell = root.FuaPopup.popup({ box, link, canvas, begun: () => settings.begun, fill: pop.open });
    let other = null, slot = '', drawn = 0;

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
      const v = pop.view(), before = drawn;
      part('.recent').hidden = part('.or').hidden = !v.rows.length;
      drawn = rows.draw(v.rows, v.save);
      end.hidden = !v.more;
      if (v.more && drawn !== before) { near.unobserve(end); near.observe(end); }
      if (slot !== JSON.stringify(v.slot)) place.replaceChildren(PLACE[v.slot.kind](v.slot));
      slot = JSON.stringify(v.slot);
      use.textContent = v.playing ? 'Restart with this ini' : 'Use this ini';
      use.disabled = !v.ready;
      document.body.classList.toggle('dropping', v.slot.kind === 'over');
      // [rc4l] What was pressed may be gone, and keys from nowhere are the game's.
      if (!box.hidden && !box.contains(document.activeElement)) shell.panel.focus({ preventScroll: true });
    });

    shell.panel.append(input);
    // [rc4l] A page already playing keeps the pop-up up until it has reloaded.
    use.addEventListener('click', async () => { if (await pop.use() && !settings.begun) root.FuaPopup.close(); });

    // [rc4l] The whole page takes a drop, since a file let go anywhere else would replace it.
    const holdsFiles = (e) => [...e.dataTransfer.types].includes('Files');
    const elsewhere = () => other && shell.away;
    window.addEventListener('dragover', (e) => {
      if (!holdsFiles(e)) return;
      e.preventDefault();
      if (elsewhere()) { root.FuaPopup.close(); other.dragging(true); return; }
      shell.open();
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

    return { dropsTo: (to) => { other = to; } };
  }

  root.FuaIniDialog = { begin };
})(window);
