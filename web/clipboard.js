// [rc4l] Copy and paste between the game and the player's system, which a browser hands over only while it handles the key pressed.
'use strict';

(function (root) {
  // [rc4l] How long after the key the game may take to say what it copies, its next frame as a rule.
  const ANSWER_MS = 1000;

  function clipboard({ win, log }) {
    const { navigator } = win;
    let pasted = '', answer = null;
    const refused = (e) => log('The clipboard was refused: ' + ((e && e.message) || e));

    // [rc4l] Asked for in the key press, as Safari wants, and filled in once the game answers; a key that copies nothing leaves the clipboard alone.
    function expectCopy() {
      const text = new Promise((resolve, reject) => {
        answer = resolve;
        win.setTimeout(() => { if (answer === resolve) answer = null; reject(new Error('nothing copied')); }, ANSWER_MS);
      });
      let given = false;
      const blob = text.then((t) => { given = true; return new win.Blob([t], { type: 'text/plain' }); });
      blob.catch(() => {});
      navigator.clipboard.write([new win.ClipboardItem({ 'text/plain': blob })]).catch((e) => { if (given) refused(e); });
    }

    // [rc4l] The engine's own copy, kept for a paste as well, since the browser may refuse it.
    function put(text) {
      pasted = text;
      if (answer) {
        answer(text);
        answer = null;
      } else if (navigator.clipboard) navigator.clipboard.writeText(text).catch(refused);
    }

    win.addEventListener('keydown', (e) => {
      if (!(e.ctrlKey || e.metaKey) || e.altKey) return;
      const key = e.key.toLowerCase();
      // [rc4l] SDL stops a Ctrl key's own action, and that action is what brings the paste event.
      if (key === 'v') e.preventDefault = () => {};
      // [rc4l] With Cmd it does not, and the browser would select the page or undo something in it.
      else if (e.metaKey && 'acxyz'.includes(key)) e.preventDefault();
      if ((key === 'c' || key === 'x') && !e.repeat && navigator.clipboard && win.ClipboardItem) expectCopy();
    });
    win.addEventListener('paste', (e) => { if (e.clipboardData) pasted = e.clipboardData.getData('text/plain'); });

    return { put, get: () => pasted };
  }

  const api = { clipboard };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaClipboard = api;
})(typeof window !== 'undefined' ? window : globalThis);
