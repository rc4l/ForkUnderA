// [rc4l] The pop-up on the page (iwad.js decides what it says): what a player drags or chooses goes to the asker, and its answer lets the engine start.
'use strict';

(function (root) {
  const { el, icon, given } = root.FuaElements;

  const button = (label, look, onclick) => el('button', { type: 'button', class: look, onclick }, label);
  const notice = ({ name, text }) => el('div', { class: 'notice', role: 'alert' }, name && el('strong', { title: name }, name), name ? ' ' + text : text);
  // [rc4l] A notice shows in place of the text, which keeps its room, so nothing below it moves.
  const words = (title, text, told) => el('div', { class: 'words' }, el('h1', { id: 'iwad-title' }, title), text && el('p', {}, text), told && notice(told));

  // [rc4l] The page with the pop-up in place of its loading screen, and closed again: the splash stands still from then on.
  function opened(status, box) {
    status.classList.add('asking', 'still');
    box.hidden = false;
    box.setAttribute('role', 'dialog');
    box.setAttribute('aria-labelledby', 'iwad-title');
    box.tabIndex = -1;
    return () => { status.classList.remove('asking'); box.hidden = true; box.replaceChildren(); };
  }

  // [rc4l] A message with one button, settled once it is pressed.
  function message({ status, box, title, text, label }) {
    return new Promise((resolve) => {
      const close = opened(status, box);
      box.replaceChildren(words(title, text), el('div', { class: 'touch' }, button(label, 'main', () => { close(); resolve(); })));
      box.focus();
    });
  }

  // [rc4l] A phone's browser that cannot run the game: the link is there to take elsewhere, and nothing settles.
  function stuck({ status, box, title, text }) {
    opened(status, box);
    const copy = button('Copy the link', 'main', () => navigator.clipboard.writeText(location.href).then(() => { copy.textContent = 'Copied'; }, () => { copy.textContent = 'Copy failed'; }));
    box.replaceChildren(words(title, text), el('div', { class: 'touch' }, copy));
  }

  // [rc4l] The pop-up itself, drawn again at each of the asker's changes, until its answer.
  async function ask({ status, box, asker, wanted, touch, settings, ini }) {
    // [rc4l] A phone's own file list greys out a kind it does not know, so only a computer's is told to show WADs alone.
    const input = el('input', { type: 'file', hidden: true, multiple: wanted.names.length > 1, accept: touch ? false : '.wad', onchange: () => { const files = [...input.files]; input.value = ''; if (files.length) asker.take(files); } });
    const pick = () => input.click();
    const BUTTONS = {
      file: () => button('Choose file', 'main', pick),
      folder: () => button('Use a folder', '', asker.chooseFolder),
      'another-file': () => button('Choose another', '', pick),
      'another-folder': () => button('Choose another', '', asker.chooseFolder),
    };
    const PLAY = { ready: 'Play Now!', freedoom: 'Play with Freedoom!', wait: 'Play Now!' };

    // [rc4l] What is wrong with a file shows in the middle too, in place of what was there, unless a file was taken and only could not be kept.
    function zone(z, told) {
      if (z.kind === 'list') return el('div', { class: 'list' }, ...z.items.map(({ name, added }) => el('div', {}, name, added ? el('span', { role: 'status' }, 'Added') : BUTTONS.file())));
      const buttons = z.buttons && el('div', { class: 'buttons' }, ...z.buttons.map((b) => BUTTONS[b]()));
      if (z.kind === 'touch') return el('div', { class: 'touch' }, buttons.firstChild);
      if (told && told.name) return el('div', { class: `zone ${z.kind} wrong` }, icon('warning', 40), notice(told), buttons);
      return el('div', { class: `zone ${z.kind}${z.done ? ' done' : ''}` }, icon(z.done ? 'done' : z.kind === 'folder' ? 'folder' : 'file', 40), el('div', {}, el('strong', {}, z.title), told ? notice(told) : z.text), buttons);
    }

    function draw() {
      const v = asker.view();
      const play = el('button', { type: 'button', class: 'play ' + v.play, disabled: v.play === 'wait', onclick: asker.play }, PLAY[v.play]);
      document.body.classList.toggle('dropping', v.over);
      const inWords = ['list', 'touch'].includes(v.zone.kind), { chosen } = settings;
      box.replaceChildren(words(v.title, v.text, inWords && v.notice), zone(v.zone, !v.over && v.notice), ...(chosen ? [given(chosen, settings.undo)] : []), play, input);
      box.focus({ preventScroll: true });
    }

    const close = opened(status, box);
    asker.watch(draw);
    settings.watch(draw);
    ini.dropsTo({ dragging: asker.dragging, drop: (entries) => asker.drop(entries, root.FuaFolder.find) });
    draw();
    const answer = await asker.answered;
    settings.watch(() => {});
    ini.dropsTo(null);
    document.body.classList.remove('dropping');
    close();
    return answer;
  }

  // [rc4l] What the page is asked for and does not carry, from the engine's lists as staged (tools/web/stage.mjs), or null.
  async function lacking(restartArgs, experience) {
    const asked = root.FuaIwad.askedFor(location.search, restartArgs, experience);
    if (!asked) return null;
    const [lists, carried] = await Promise.all(['data/iwads.json', 'data/files.json'].map(async (url) => (await fetch(url)).json()));
    const wanted = root.FuaIwad.need(asked, lists, carried.map((f) => f.name), root.FuaIwad.freedoomAllowed(location.search, experience));
    return wanted && { ...wanted, versions: lists.versions };
  }

  // [rc4l] The page's start: stuck is whether this browser was told it cannot run the game, and answered what to start on (iwad.js's answer, or null for the page's own arguments) and whether anything popped up on the way; soFar is that answer as things stand.
  function begin({ status, box, folder, store, restartArgs, experience, settings, ini, log }) {
    const wanting = lacking(restartArgs, experience).catch((e) => { log('The game asked for could not be looked up: ' + (e.message || e)); return null; });
    const unable = wanting.then((wanted) => wanted && root.FuaIwad.cannotRun(navigator));
    let soFar = () => null;
    async function answer() {
      const [wanted, cannot] = await Promise.all([wanting, unable, folder.recall()]);
      if (cannot) stuck({ status, box, ...cannot });
      // [rc4l] With no WebGPU the page shows its error, and there is no use in asking for a file first.
      if (!wanted || !navigator.gpu) return { answer: null, popped: false };
      const touch = root.FuaIwad.touchOnly(navigator, (query) => matchMedia(query).matches);
      if (touch) await message({ status, box, title: 'Phones and tablets aren’t supported yet', text: 'You can still try, but there are no touch controls.', label: 'Continue' });
      const asker = root.FuaIwad.asker({ wanted, versions: wanted.versions, store, folder, touch, takeIni: settings.take });
      soFar = asker.soFar;
      const kept = await asker.settle();
      return kept ? { answer: kept, popped: touch } : { answer: await ask({ status, box, asker, wanted, touch, settings, ini }), popped: true };
    }
    // [rc4l] Whatever goes wrong while asking, the page starts as it would have without it.
    const answered = answer().catch((e) => { log('The game asked for could not be checked: ' + (e.message || e)); return { answer: null, popped: false }; });
    return { stuck: unable.then(Boolean), answered, soFar: () => soFar() };
  }

  root.FuaIwadDialog = { begin };
})(window);
