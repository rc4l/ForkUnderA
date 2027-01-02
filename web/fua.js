// [rc4l] The page's half of the browser build, wired together: the WebGPU device (gpu.js), the data (data.js), the player's home (home.js), settings files (ini.js), WADs (wads.js) and folder (folder.js), the pop-ups for a game the page lacks (iwad.js), for those settings and for the files the game is on (cache.js), crashes (crashreport.js), an experience's own page (experience.js), and main run once the device and the data are ready.
'use strict';

(function () {
  const statusEl = document.getElementById('status');
  const statusText = document.getElementById('status-text');
  const progress = document.getElementById('progress');
  const consoleEl = document.getElementById('console');
  const errorEl = document.getElementById('error');
  const errorText = document.getElementById('error-text');
  const reportEl = document.getElementById('report');
  const reportStatus = document.getElementById('report-status');
  const canvas = document.getElementById('canvas');
  const again = document.getElementById('again');

  function log(text) {
    console.log(text);
    consoleEl.textContent += text + '\n';
    if (consoleEl.textContent.length > 200000) consoleEl.textContent = consoleEl.textContent.slice(-100000);
  }
  // [rc4l] The engine's pointer lock requests, refusals logged instead of thrown into its frame (pointer.js).
  FuaPointer.guard(canvas, log);
  // [rc4l] SDL told of every change of the canvas's size, so the mouse is scaled alike on both axes (pointer.js).
  FuaPointer.followSize(canvas, window, window.ResizeObserver);
  // [rc4l] The player's clipboard for the engine's text boxes, ahead of SDL's own key handling (clipboard.js).
  const clipboard = FuaClipboard.clipboard({ win: window, log });

  // [rc4l] A file the player saves from the page: a crash report, a screenshot or a telemetry file.
  function download(blob, name) {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);
  }

  let keepSplash = () => {};

  function fail(text) {
    statusEl.hidden = true;
    errorEl.hidden = false;
    errorText.textContent = text;
  }

  // [rc4l] Crash reports (crashreport.js): the engine tells the page about the game as it changes, and whatever stops the game is reported once, offered on the error panel to copy or save.
  const crashes = FuaCrash.reporter({ send: FuaCrash.fetchSend, browser: navigator.userAgent, log: () => consoleEl.textContent.split('\n') });
  let crashed = false;
  function crash(kind, message, stack) {
    if (crashed) return;
    crashed = true;
    running = false;
    // [rc4l] The game does not play on behind the panel, as it did when only its drawing had failed.
    if (Module.pauseMainLoop) Module.pauseMainLoop();
    if (document.pointerLockElement) document.exitPointerLock();
    fail(kind === 'fatal' ? message : 'The game crashed: ' + message);
    reportStatus.textContent = 'Preparing a report…';
    reportEl.hidden = false;
    crashes.report(kind, message, stack).then((r) => { reportStatus.textContent = r.status; });
  }
  document.getElementById('report-copy').addEventListener('click', (e) => {
    const last = crashes.last();
    if (!last) return;
    navigator.clipboard.writeText(last.text).then(() => { e.target.textContent = 'Copied'; }, () => { e.target.textContent = 'Copy failed'; });
  });
  document.getElementById('report-save').addEventListener('click', () => {
    const last = crashes.last();
    if (last) download(new Blob([last.text], { type: 'text/plain' }), 'forkundera-crash-' + last.event.event_id.slice(0, 8) + '.txt');
  });
  // [rc4l] An error that escapes the engine's frame stops its loop, so it is a crash once the engine is running; a quit's exit is not one.
  function escaped(error, message) {
    if (!running || (error && error.name === 'ExitStatus')) return;
    crash('exception', (error && error.message) || message || String(error), error && error.stack);
  }
  window.addEventListener('error', (e) => escaped(e.error, e.message));
  window.addEventListener('unhandledrejection', (e) => escaped(e.reason, ''));

  function setStatus(text, fraction) {
    statusText.textContent = text;
    if (fraction !== undefined) progress.value = fraction;
  }

  // [rc4l] The device's errors: each logged, the first reported, and one that leaves the game unable to draw a crash.
  const gpuError = FuaCrash.gpuErrorHandler({
    log,
    report: (message) => crashes.report('webgpu', message, '').then((r) => { if (r.delivered) log('A report of it was sent to the developers.'); }),
    stop: (why) => crash('drawing stopped', why, ''),
    now: () => performance.now(),
    isOutOfMemory: (error) => typeof GPUOutOfMemoryError !== 'undefined' && error instanceof GPUOutOfMemoryError,
  });

  // [rc4l] Whether the engine is still there to write its config, from main until it quits or fails.
  let running = false;
  let saveHome = () => Promise.resolve(true);

  // [rc4l] A restart is a page reload, once the config and saves are stored so it keeps them, and the engine's arguments when it gives them start the next load.
  function restart(args) {
    if (args) FuaWads.keepRestartArgs(args);
    saveHome(true).finally(() => location.reload());
  }

  // [rc4l] The engine quit, having written its config: everything is stored and the page offers to start again, unless an error is showing.
  function ended() {
    running = false;
    saveHome(true).finally(() => {
      if (!errorEl.hidden) return;
      keepSplash();
      setStatus('You quit the game.');
      progress.hidden = true;
      again.hidden = false;
      statusEl.hidden = false;
    });
  }

  // [rc4l] A screenshot: the canvas holds a frame only until the task that drew it ends, so the engine asks during the frame and the page saves the canvas just after it, as a download named as the engine named it.
  let shotName = null;
  function captureFrame(path) {
    shotName = path.split('/').pop();
  }
  function afterFrame() {
    if (shotName === null) return;
    const name = shotName;
    shotName = null;
    canvas.toBlob((blob) => {
      if (!blob) { log('The screenshot could not be made.'); return; }
      log('Downloading ' + name);
      download(blob, name);
    }, 'image/png');
  }

  // [rc4l] The experience this page was made for (experience.js), which a restart onto other arguments leaves, and the files either still loads.
  const restartArgs = FuaWads.takeRestartArgs();
  const made = FuaExperience.read(document);
  const experience = restartArgs ? null : made;
  const linked = FuaExperience.filesFor(made, restartArgs);
  if (experience) {
    document.title = experience.name;
    document.getElementById('experience-name').textContent = experience.name;
  }

  // [rc4l] The settings file this page plays on, and the pop-up to change it (ini.js, inidialog.js): a file chosen while the game runs is taken up by starting it again as the page did.
  const settings = FuaIni.settings({ link: FuaIni.linkOf(made, FuaExperience.stays(made, restartArgs), location.pathname), log });
  const ini = FuaIniDialog.begin({ box: document.getElementById('ini'), link: document.getElementById('ini-link'), canvas, settings, saveFile: download, restart: () => restart(restartArgs ? JSON.stringify(restartArgs) : undefined) });

  // [rc4l] What the page downloads, known before the engine is here to be given it.
  const files = FuaData.listed({ more: linked });

  let deviceReady, runtimeReady;
  const device = new Promise((r) => (deviceReady = r));
  const runtime = new Promise((r) => (runtimeReady = r));

  window.Module = {
    canvas,
    print: log,
    printErr: log,
    setStatus: () => {},
    onRuntimeInitialized: () => runtimeReady(),
    onAbort: (what) => crash('abort', 'The engine stopped: ' + what, new Error().stack),
    fuaFatal: (text) => crash('fatal', text, new Error().stack),
    fuaCrashContext: (json) => crashes.setContext(json),
    // [rc4l] The reporter itself, for checks that send a report or read what the engine told it.
    fuaCrashReporter: crashes,
    fuaRestart: restart,
    fuaExit: ended,
    fuaCaptureFrame: captureFrame,
    // [rc4l] A file the engine wrote for the player (features/telemetry), downloaded as it named it.
    fuaOfferFile: (path) => {
      const name = path.split('/').pop();
      log('Downloading ' + name);
      download(new Blob([Module.FS.readFile(path)], { type: 'text/plain' }), name);
    },
    postMainLoop: afterFrame,
    preRun: [() => {
      const FS = Module.FS;
      Module.addRunDependency('fua-data');
      const onProgress = (name, fraction) => {
        setStatus((linked.some((f) => f.name === name) ? 'Downloading ' : 'Loading ') + name, fraction);
        cache.step();
      };
      const loading = FuaData.fetchAll({ FS, files, onProgress, onFile: cache.arrived });
      // [rc4l] The settings an earlier build kept in the home, for the first visit since.
      const home = FuaHome.mount(FS, Module.IDBFS || FS.filesystems.IDBFS, log).then(() => {
        const old = FuaHome.find(FS, 'forkundera.ini');
        return settings.prepare(old ? FuaIniFormat.fromBytes(FS.readFile(old)) : '');
      });
      Promise.all([loading, home, FuaWads.load(FS).then((a) => { wadArgs = a; cache.arrived(); })])
        .then(() => Module.removeRunDependency('fua-data'))
        .catch((e) => fail(String(e.message || e)));
    }],
  };
  // [rc4l] -iwad and -file for the player's own WADs, which the panel chose, unless a restart handed this load the engine's own arguments or the page was made for an experience.
  let wadArgs = [];
  Module.fuaRestartArgs = restartArgs;
  FuaWads.panel(restart);

  // [rc4l] The game this page asks for when it does not carry it, the player asked for their copy (iwaddialog.js), and the folder they may have given the page.
  const folder = FuaFolder.folder();
  const iwad = FuaIwadDialog.begin({ status: statusEl, box: document.getElementById('iwad'), folder, store: FuaWads, restartArgs, experience, settings, ini, log });

  // [rc4l] What the engine starts on, before its settings and after the IWAD's answer, for "View WADs" to list.
  const startsOn = () => restartArgs || [...(experience ? FuaExperience.argsFor(experience) : wadArgs), ...FuaCache.queryArgs(location.search)];
  const cache = FuaCache.cache({ list: () => FuaCache.wanted(startsOn(), iwad.soFar()), on: FuaCache.disk(() => Module.FS), saveFile: download, log });
  files.then(cache.coming, () => {});
  iwad.answered.then(cache.arrived);
  FuaCacheDialog.begin({ box: document.getElementById('cache'), link: document.getElementById('cache-link'), canvas, begun: () => settings.begun, cache });

  FuaGpu.makeDevice(navigator.gpu).then(({ device: d, adapter }) => {
    crashes.setAdapter(adapter);
    d.lost.then((lost) => crash('device lost', 'The graphics device was lost: ' + lost.message, ''));
    d.addEventListener('uncapturederror', (e) => gpuError(e.error));
    Module.fuaGpuLedger = FuaGpu.track(d);
    Module.preinitializedWebGPUDevice = d;
    deviceReady();
  }).catch(async (e) => { if (!(await iwad.stuck)) fail(String(e.message || e)); });

  // [rc4l] --splash-ms in fua.css is the animation's length, kept beside its timings; the engine's start blocks the page, so it waits for the animation, except after a pop-up, which leaves it standing still.
  const splashLength = parseFloat(getComputedStyle(statusEl).getPropertyValue('--splash-ms')) || 0;
  const splash = iwad.answered.then(({ popped }) => FuaSplash.played(FuaSplash.holdMs(performance.now(), splashLength, popped || matchMedia('(prefers-reduced-motion: reduce)').matches)));

  let answer = null;
  // [rc4l] The start waits for a pop-up to be out of the way, the last time just before the engine takes the page.
  Promise.all([iwad.answered, device, runtime, splash]).then(async ([given]) => {
    await FuaPopup.closed();
    answer = given.answer;
    for (const f of answer ? answer.files : []) Module.FS.writeFile('/' + f.name, new Uint8Array(f.data));
    Module.fuaCopies = FuaCopies.copies();
    Module.fuaClipboard = clipboard;
    Module.fuaSite = FuaSite.site({ copies: Module.fuaCopies, FS: Module.FS, log });
    if (folder.ready) Module.fuaFolder = FuaFolder.forEngine(folder, Module.fuaCopies, Module.FS, log);
    setStatus('Launching FUA...', 1);
    statusEl.classList.add('launching');
    return FuaSplash.painted();
  }).then(FuaPopup.closed).then(() => settings.begin(Module.FS)).then(() => {
    // [rc4l] A console command, for the page's controls and for tests driving the engine; one that quits ends the engine rather than failing.
    Module.fuaCommand = (text) => {
      try { Module.ccall('fua_command', null, ['string'], [text]); }
      catch (e) { if (!e || e.name !== 'ExitStatus') throw e; }
    };
    keepSplash = FuaSplash.reveal(statusEl);
    // [rc4l] Module.fuaSaving is the store in progress, or the last one, for tests to wait on.
    // [rc4l] The config written quietly, false when the engine could not write it.
    Module.fuaWriteConfig = () => Module.ccall('fua_write_config', 'number', [], []) !== 0;
    const writeConfig = () => {
      if (running && !Module.fuaWriteConfig()) log('The config could not be written.');
      return settings.keep(Module.FS);
    };
    saveHome = FuaHome.keeper({ FS: Module.FS, log, writeConfig, onSaving: (p) => { Module.fuaSaving = p; } });
    canvas.focus();
    running = true;
    Module.callMain(FuaIni.startArgs(FuaIwad.startArgs(restartArgs || (experience ? FuaExperience.argsFor(experience) : wadArgs), answer)));
  });

  document.getElementById('page-tools').hidden = !FuaSplash.toolsShown(location.search);
  document.getElementById('fullscreen').addEventListener('click', () => canvas.requestFullscreen());
  again.addEventListener('click', () => location.reload());
})();
