// [rc4l] What the pop-ups behind the links under the game share (inidialog.js, cachedialog.js): one shows at a time, over the page's main part, and the engine's start waits until none does.
'use strict';

(function (root) {
  const { iconButton } = root.FuaElements;
  let shown = null, waiting = [];

  // [rc4l] Settled once no pop-up shows; one that gives way to another keeps it waiting.
  const closed = () => (shown ? new Promise((done) => waiting.push(done)) : Promise.resolve());

  function close() {
    if (!shown) return;
    const { hide, back } = shown;
    shown = null;
    hide();
    back().focus({ preventScroll: true });
    for (const done of waiting.splice(0)) done();
  }

  // [rc4l] box is the pop-up and link what opens it, once fill has settled what it shows. begun says whether the game is there to go back to.
  function popup({ box, link, canvas, begun, fill }) {
    const panel = box.querySelector('section');
    let opening = false;

    const behind = (inert) => { for (const e of box.parentElement.children) if (e !== box) e.inert = inert; };
    const hide = () => { box.hidden = true; behind(false); };

    async function open() {
      if (opening || !box.hidden) return;
      opening = true;
      await fill();
      opening = false;
      if (document.fullscreenElement) document.exitFullscreen();
      if (document.pointerLockElement) document.exitPointerLock();
      if (shown) shown.hide();
      shown = { hide, back: () => (begun() ? canvas : link) };
      behind(true);
      box.classList.toggle('playing', begun());
      box.hidden = false;
      panel.querySelector('.files').scrollTop = 0;
      panel.focus({ preventScroll: true });
    }

    const cross = iconButton('cross', 18, 'Close', close);
    cross.classList.add('close');
    panel.prepend(cross);
    link.addEventListener('click', open);
    // [rc4l] The game takes every key pressed on the page and stops it from typing; one let go still reaches it, so none stays held.
    for (const type of ['keydown', 'keypress']) box.addEventListener(type, (e) => e.stopPropagation());

    return { open, panel, get away() { return box.hidden && !opening; } };
  }

  root.FuaPopup = { popup, close, closed };
})(window);
