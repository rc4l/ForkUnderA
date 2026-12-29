// [rc4l] The pop-up behind "View WADs" (cache.js decides what it shows).
'use strict';

(function (root) {
  const { el, icon, ring, rowsOf } = root.FuaElements;

  // [rc4l] What stands at a row's end, all in the same room: an arrow, with a ring round it while the file is on its way, only the ring once that one is asked for, and a tick.
  const MARKS = {
    here: () => [icon('download', 20)],
    coming: () => [ring(), icon('download', 14)],
    asked: () => [ring()],
    saved: () => [icon('tick', 20)],
  };
  const LABELS = {
    here: (r) => `Download ${r.name}, ${r.size}`,
    coming: (r) => `Download ${r.name}, ${r.size}`,
    asked: (r) => `${r.name} downloads as soon as it’s here`,
    saved: (r) => `Downloaded ${r.name}`,
  };

  function row(id, cache) {
    const name = el('strong'), size = el('span'), mark = el('span', { class: 'mark' });
    const button = el('button', { type: 'button', class: 'wad', onclick: () => cache.ask([id]) }, name, size, mark);
    let state = '';
    function draw(r) {
      name.textContent = r.name;
      size.textContent = r.size;
      button.setAttribute('aria-label', LABELS[r.state](r));
      if (state !== r.state) mark.replaceChildren(...MARKS[r.state]());
      state = r.state;
      mark.className = 'mark ' + state;
      const round = mark.querySelector('.ring');
      if (round) round.fill(r.part);
    }
    return { box: el('div', { class: 'row' }, button), draw };
  }

  function begin({ box, link, canvas, begun, cache }) {
    const all = box.querySelector('.use');
    const rows = rowsOf(box.querySelector('.files'), (id) => row(id, cache));
    let due = false;

    function draw() {
      const v = cache.view();
      rows.draw(v.rows);
      all.textContent = 'Download all' + (v.total && ` (${v.total})`);
      all.disabled = !v.ready;
    }

    const pop = root.FuaPopup.popup({ box, link, canvas, begun, fill: () => { cache.open(); draw(); } });
    // [rc4l] A download steps many times a frame, and only what is seen is drawn.
    cache.watch(() => {
      if (due || box.hidden) return;
      due = true;
      requestAnimationFrame(() => {
        due = false;
        draw();
        if (!box.hidden && !box.contains(document.activeElement)) pop.panel.focus({ preventScroll: true });
      });
    });
    all.addEventListener('click', cache.all);
  }

  root.FuaCacheDialog = { begin };
})(window);
