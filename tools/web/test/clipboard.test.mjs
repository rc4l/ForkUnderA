import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const FuaClipboard = createRequire(import.meta.url)('../../../web/clipboard.js');

// [rc4l] A page whose clipboard keeps what a browser would put in the system's, or refuses it.
function page({ refuses = false, writes = true } = {}) {
  const handlers = {}, system = { text: 'before' }, said = [], timers = [];
  const refuse = () => Promise.reject(new Error('not allowed'));
  const win = {
    Blob: class { constructor(parts) { this.text = parts.join(''); } },
    ClipboardItem: writes ? class { constructor(data) { this.data = data; } } : undefined,
    setTimeout: (f) => timers.push(f),
    addEventListener: (type, f) => { handlers[type] = f; },
    navigator: { clipboard: {
      writeText: (t) => (refuses ? refuse() : Promise.resolve().then(() => { system.text = t; })),
      write: async ([item]) => { const blob = await item.data['text/plain']; if (refuses) throw new Error('not allowed'); system.text = blob.text; },
    } },
  };
  const key = (name, mods = {}) => {
    const e = { key: name, ctrlKey: false, metaKey: false, altKey: false, repeat: false, stopped: false, preventDefault() { this.stopped = true; }, ...mods };
    handlers.keydown(e);
    return e;
  };
  return { clip: FuaClipboard.clipboard({ win, log: (l) => said.push(l) }), key, system, said, timers, win,
    paste: (text) => handlers.paste({ clipboardData: text === null ? null : { getData: () => text } }), settle: () => new Promise((r) => setTimeout(r, 0)) };
}

test('a key that copies puts the game\'s text in the clipboard once the game answers', async () => {
  const p = page();
  p.key('c', { ctrlKey: true });
  await p.settle();
  assert.equal(p.system.text, 'before');
  p.clip.put('0.525');
  await p.settle();
  assert.equal(p.system.text, '0.525');
  assert.equal(p.clip.get(), '0.525', 'and pastes back in the game');
  p.timers.forEach((f) => f());
  await p.settle();
  assert.deepEqual(p.said, []);
});

test('a key that copies nothing leaves the clipboard alone', async () => {
  const p = page();
  p.key('x', { metaKey: true });
  p.timers.forEach((f) => f());
  await p.settle();
  assert.equal(p.system.text, 'before');
  assert.deepEqual(p.said, []);
  p.clip.put('later');
  await p.settle();
  assert.equal(p.system.text, 'later', 'a copy with no key is written directly');
});

test('a browser without clipboard items, or without a clipboard, still copies within the game', async () => {
  const old = page({ writes: false });
  old.key('c', { ctrlKey: true });
  old.clip.put('a');
  await old.settle();
  assert.equal(old.system.text, 'a');
  const none = page();
  none.win.navigator.clipboard = undefined;
  none.key('c', { ctrlKey: true });
  none.clip.put('b');
  assert.equal(none.clip.get(), 'b');
});

test('a refusal is logged and the game keeps its own copy', async () => {
  const p = page({ refuses: true });
  p.key('c', { ctrlKey: true });
  p.clip.put('a');
  await p.settle();
  p.clip.put('b');
  await p.settle();
  assert.deepEqual(p.said, ['The clipboard was refused: not allowed', 'The clipboard was refused: not allowed']);
  assert.equal(p.clip.get(), 'b');
});

// [rc4l] SDL prevents the default of every Ctrl key, and a prevented Ctrl+V brings no paste event.
test('Ctrl+V keeps its paste event, which the game then reads', () => {
  const p = page();
  const v = p.key('v', { ctrlKey: true });
  v.preventDefault();
  assert.equal(v.stopped, false);
  p.paste('from outside');
  assert.equal(p.clip.get(), 'from outside');
  p.paste(null);
  assert.equal(p.clip.get(), 'from outside');
});

test('Cmd keys act on the game and not on the page, and other keys are left alone', () => {
  const p = page();
  assert.equal(p.key('a', { metaKey: true }).stopped, true);
  assert.equal(p.key('z', { metaKey: true }).stopped, true);
  assert.equal(p.key('r', { metaKey: true }).stopped, false);
  assert.equal(p.key('a', { ctrlKey: true }).stopped, false);
  const plain = p.key('v');
  plain.preventDefault();
  assert.equal(plain.stopped, true);
});
