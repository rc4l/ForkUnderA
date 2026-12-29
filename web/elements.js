// [rc4l] What the page's pop-ups (iwaddialog.js, inidialog.js, cachedialog.js) are built from.
'use strict';

(function (root) {
  // [rc4l] Each icon's own size, its line's width and its lines.
  const ICONS = {
    file: [40, 2, '<path d="M23 5H11a3 3 0 0 0-3 3v24a3 3 0 0 0 3 3h18a3 3 0 0 0 3-3V14z"/><path d="M23 5v9h9"/><path d="M20 19v10"/><path d="M15.5 24.500 20 29l4.500-4.500"/>'],
    folder: [40, 2, '<path d="M5 12a3 3 0 0 1 3-3h8l4 4h12a3 3 0 0 1 3 3v13a3 3 0 0 1-3 3H8a3 3 0 0 1-3-3z"/>'],
    done: [40, 3, '<circle cx="20" cy="20" r="15"/><path d="M13.500 20.500l4.500 4.500 8.500-9.500"/>'],
    warning: [28, 2.2, '<path d="M14 4 25.500 24H2.500z"/><path d="M14 11.500v5.500"/><path d="M14 20.700v.1"/>'],
    cross: [18, 2, '<path d="M3 3l12 12M15 3 3 15"/>'],
    rename: [20, 1.7, '<path d="M3 17l.8-3.600L13.600 3.600a1.600 1.600 0 0 1 2.300 0l.5.5a1.600 1.600 0 0 1 0 2.300L6.600 16.200z"/><path d="M12 5.200 14.800 8"/>'],
    download: [20, 1.7, '<path d="M10 3v9.500"/><path d="M6 9l4 4 4-4"/><path d="M3.500 16.500h13"/>'],
    tick: [20, 2.4, '<path d="M4 10.500l4 4 8-9"/>'],
    trash: [20, 1.9, '<path d="M3 5h14"/><path d="M7.500 5V3h5v2"/><path d="M4.700 5l.8 12h9l.8-12"/><path d="M8.300 8.500v5M11.700 8.500v5"/>'],
  };
  const PROGRAMS = { forkundera: 'ForkUnderA', zandronum: 'Zandronum', uzdoom: 'UZDoom', gzdoom: 'GZDoom' };

  // [rc4l] An element with its attributes (on... being a listener) and children, whose text is never read as HTML.
  function el(tag, attributes = {}, ...children) {
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(attributes)) {
      if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
      else if (v !== false) e.setAttribute(k, v === true ? '' : v);
    }
    e.append(...children.filter((c) => c));
    return e;
  }

  function icon(name, size) {
    const [own, width, lines] = ICONS[name], box = document.createElement('div');
    box.innerHTML = `<svg class="${name}" aria-hidden="true" width="${size}" height="${size}" viewBox="0 0 ${own} ${own}" fill="none" stroke="currentColor" stroke-width="${width}" stroke-linecap="round" stroke-linejoin="round">${lines}</svg>`;
    return box.firstChild;
  }

  // [rc4l] A button that is only an icon, its label read out and shown on hover.
  function iconButton(name, size, label, onclick) {
    const button = el('button', { type: 'button', class: 'icon', onclick });
    showIcon(button, name, size, label);
    return button;
  }

  function showIcon(button, name, size, label) {
    if (button.dataset.icon !== name) button.replaceChildren(icon(name, size));
    button.dataset.icon = name;
    button.title = label;
    button.setAttribute('aria-label', label);
  }

  // [rc4l] A file the player gave on one line: the program it's from or a warning, its name, what is wrong with it, and an X to go back.
  function given({ name, from, text }, clear) {
    const mark = from ? el('img', { src: `ini-${from}.png`, alt: PROGRAMS[from], title: PROGRAMS[from], width: 32, height: 32 }) : icon('warning', 28);
    return el('div', { class: 'given' + (from ? '' : ' wrong'), role: from ? 'status' : 'alert' }, mark, el('div', {}, el('strong', { title: name }, name), text), iconButton('cross', 18, 'Clear', clear));
  }

  // [rc4l] A ring that fills as a file arrives, by fill(0 to 1).
  function ring() {
    const box = document.createElement('div'), round = 2 * Math.PI * 12;
    box.innerHTML = '<svg class="ring" aria-hidden="true" width="28" height="28" viewBox="0 0 28 28" fill="none" stroke-width="2.5"><circle cx="14" cy="14" r="12"/><circle cx="14" cy="14" r="12" transform="rotate(-90 14 14)"/></svg>';
    const svg = box.firstChild;
    svg.fill = (part) => svg.lastChild.setAttribute('stroke-dasharray', `${(part * round).toFixed(1)} ${round.toFixed(1)}`);
    return svg;
  }

  // [rc4l] A list's rows, one for each item's id, made once and drawn again in place, so the list keeps its scroll and a row its focus; draw gives how many there are.
  function rowsOf(list, make) {
    const rows = new Map();
    return {
      draw(items, ...more) {
        for (const [id, { box: gone }] of rows) if (!items.some((r) => r.id === id)) { gone.remove(); rows.delete(id); }
        items.forEach((r, i) => {
          if (!rows.has(r.id)) rows.set(r.id, make(r.id));
          const { box: at, draw } = rows.get(r.id);
          if (list.children[i] !== at) list.insertBefore(at, list.children[i]);
          draw(r, ...more);
        });
        return rows.size;
      },
    };
  }

  root.FuaElements = { el, icon, iconButton, showIcon, given, ring, rowsOf };
})(window);
