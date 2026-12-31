import { test } from 'node:test';
import assert from 'node:assert/strict';
import { pageTrimmed, splashReady, CHECKS, LIGHT_VANTAGES, LIT_FLOOR, blankGame, browserOptions, lightTableSends, checkUrl, configuredOnce, crashOffered, crosshairCentred, destroyedAsReleased, dynresFollows, everyFormatPlayed, frameLimited, gpuError, gridMatches, heardAtDistance, heldOnce, judge, marked, notIn, playedOnce, reportSent, saveLoads, savePicture, selectChecks, soakHeld, soundStarts, stoppedOffered, storedQuietly, threadedWithSound } from '../check.mjs';
import { selftestPassed } from '../check.mjs';
import { fileNeeded, folderUsed, freedoomPlayed, iwadKept, iwadTaken, linkFailed, siteUsed, wadsRetrieved } from '../check.mjs';
import { encodePNG } from '../../fuactl/src/pngcore.mjs';
import { BOXES as POINTLIGHT_BOXES } from '../../fuactl/scenarios/pointlight.mjs';

test('a check fails when its line never came', () => {
  assert.deepEqual(judge({ until: 'x' }, null), { ok: false, reason: 'no line matched /x/' });
});

test('a check fails with what its evaluation threw', () => {
  assert.deepEqual(judge({ until: 'x', expect: () => '' }, '[eval] threw Exception'), { ok: false, reason: 'threw Exception' });
});

test('a check without an expectation passes on its line', () => {
  assert.deepEqual(judge({ until: 'x' }, '[log] x'), { ok: true });
});

test('an expectation reads the evaluation and names what is wrong', () => {
  const quit = CHECKS.find((c) => c.name.startsWith('quitting'));
  assert.deepEqual(judge(quit, '[eval] {"again":true,"frames":0}'), { ok: true });
  assert.deepEqual(judge(quit, '[eval] {"again":false,"frames":0}'), { ok: false, reason: 'the page did not offer to play again' });
  assert.deepEqual(judge(quit, '[eval] {"again":true,"frames":3}'), { ok: false, reason: '3 frames ran after quitting' });
});

test('an error check tells a fatal error from a recoverable one by the page and the frames', () => {
  const named = (n) => CHECKS.find((c) => c.name.startsWith(n));
  const recoverable = named('a recoverable error');
  assert.deepEqual(judge(recoverable, '[eval] {"frames":40,"shown":false}'), { ok: true });
  assert.deepEqual(judge(recoverable, '[eval] {"frames":40,"shown":true}'), { ok: false, reason: 'the page showed it as fatal' });
  assert.deepEqual(judge(recoverable, '[eval] {"frames":0,"shown":false}'), { ok: false, reason: 'no frames ran after it' });
  const fatal = named('a fatal error');
  assert.deepEqual(judge(fatal, '[eval] {"frames":0,"shown":"checking"}'), { ok: true });
  assert.deepEqual(judge(fatal, '[eval] {"frames":0,"shown":""}'), { ok: false, reason: 'the page did not show it' });
  assert.deepEqual(judge(fatal, '[eval] {"frames":2,"shown":"checking"}'), { ok: false, reason: '2 frames ran after it' });
});

// [rc4l] A 10x10 RGB image whose pixel at x, y is fill(x, y).
function image(fill) {
  const data = Buffer.alloc(10 * 10 * 3);
  for (let y = 0; y < 10; y++) for (let x = 0; x < 10; x++) data.fill(fill(x, y), (y * 10 + x) * 3, (y * 10 + x) * 3 + 3);
  return { w: 10, h: 10, channels: 3, colorType: 2, data };
}

test('a screenshot shows the game unless it is black or one flat colour', () => {
  assert.equal(blankGame(image((x) => x * 20)), '');
  assert.match(blankGame(image(() => 0)), /^the game is black/);
  assert.match(blankGame(image(() => 128)), /^the game is one flat colour/);
});

test('a resized frame keeps its crosshair in the middle', () => {
  const at = (cx) => image((x) => (x === cx ? 0 : 60));
  const green = (cx) => { const img = at(cx); for (let y = 0; y < 10; y++) img.data.set([0, 255, 0], (y * 10 + cx) * 3); return img; };
  assert.equal(crosshairCentred(green(5)), '');
  assert.equal(crosshairCentred(green(8)), 'the crosshair is at 80% across, not the middle');
  assert.equal(crosshairCentred(image(() => 60)), 'no crosshair in the frame');
});

test('a check that wants a screenshot fails without one or with a blank one', () => {
  const draws = CHECKS[0];
  assert.ok(draws.download);
  assert.deepEqual(judge(draws, '[eval] "drawn"', image((x) => x * 20)), { ok: true });
  assert.deepEqual(judge(draws, '[eval] "drawn"', null), { ok: false, reason: 'no screenshot' });
  assert.equal(judge(draws, '[eval] "drawn"', image(() => 0)).ok, false);
});

test('the sound check wants a context that waited for the click and ran after it', () => {
  assert.equal(soundStarts({ before: ['suspended'], after: ['running'], played: 12 }), '');
  assert.equal(soundStarts({ before: ['suspended'], after: ['running'], played: 0 }), 'nothing played in the six seconds after the click');
  assert.equal(soundStarts({ before: [], after: [] }), 'the engine made no audio context');
  assert.equal(soundStarts({ before: ['running'], after: ['running'] }), 'the sound did not wait for a click (running)');
  assert.equal(soundStarts({ before: ['suspended'], after: ['suspended'] }), 'the sound stayed suspended after a click');
});

test('a save needs its own picture, not the placeholder', () => {
  assert.equal(savePicture({ found: true, width: 216, height: 162, range: 120 }), '');
  assert.equal(savePicture({ found: true, width: 216, height: 162, range: 0 }), "the save's picture is one flat colour (range 0)");
  assert.equal(savePicture({ found: false }), 'the save was not written');
  assert.equal(savePicture({ found: true, width: 1, height: 1 }), 'the save kept its placeholder picture (1x1)');
});

test('a save comes back when the file is there and the engine takes it', () => {
  assert.equal(saveLoads({ found: true, said: 'map01 - entryway\n' }), '');
  assert.equal(saveLoads({ found: false }), 'the save was gone after the reload');
  assert.equal(saveLoads({ found: true, said: 'Could not read savegame x\n' }), 'loading it said: Could not read savegame x');
});

test('--only picks the checks whose names contain its text', () => {
  assert.equal(selectChecks(CHECKS, null), CHECKS);
  assert.deepEqual(selectChecks(CHECKS, 'save').map((c) => c.name), ['a save gets its picture', 'a save survives a reload and loads']);
});

test('--only takes several texts at |, in the order the suite runs them', () => {
  const names = selectChecks(CHECKS, 'reloading the level | the canvas is configured once').map((c) => c.name);
  assert.deepEqual(names, ['the canvas is configured once through a level start', 'reloading the level holds no more memory']);
  assert.equal(selectChecks(CHECKS, ' | ').length, 0);
});

test('the checks run in the order a profile carries state through', () => {
  const names = CHECKS.map((c) => c.name);
  assert.ok(names.indexOf('quitting stops the loop and offers to play again') < names.indexOf('a reload keeps what was set before quitting'));
  assert.ok(names.indexOf('leaving the page stores the config without a word in the console') < names.indexOf('a reload keeps what was set before leaving'));
  assert.ok(names.indexOf('a save gets its picture') < names.indexOf('a save survives a reload and loads'));
});

test('any device error fails a check, named by its first line', () => {
  const lines = ['[log] map01', '[log] WebGPU error: Validation Error\n\nCaused by:\n  In Device::create_bind_group', '[log] WebGPU error: later'];
  assert.equal(gpuError(lines), 'the device reported: Validation Error Caused by: In Device::create_bind_group');
  assert.equal(gpuError(['[log] map01']), '');
  assert.deepEqual(judge({ until: 'x' }, '[log] x', null, lines), { ok: false, reason: gpuError(lines) });
  assert.deepEqual(judge({ until: 'x' }, '[log] x', null, ['[log] map01']), { ok: true });
});

test('a check that makes a device error on purpose is not failed by it', () => {
  const lines = ['[log] WebGPU error: checking out of memory'];
  assert.deepEqual(judge({ until: 'x', deviceError: true }, '[log] x', null, lines), { ok: true });
});

test('a game that can no longer draw has to show it, offer its report and stop the loop', () => {
  const good = { frames: 0, shown: 'The game crashed: out of graphics memory (checking out of memory)', offered: true };
  assert.equal(stoppedOffered(good), '');
  assert.equal(stoppedOffered({ ...good, shown: '' }), 'the page showed ""');
  assert.equal(stoppedOffered({ ...good, offered: false }), 'the page offered no report');
  assert.equal(stoppedOffered({ ...good, frames: 3 }), '3 frames ran after it');
});

// [rc4l] Twenty sizes held twenty sets of six screen textures before the backend destroyed what it let go of.
test('resizing may hold one more set of screen targets, not one per size', () => {
  assert.equal(heldOnce({ before: 6, after: 6 }), '');
  assert.equal(heldOnce({ before: 6, after: 12 }), '');
  assert.equal(heldOnce({ before: 6, after: 126 }), '120 more screen-sized textures were held after the resizes (6 before)');
});

test('the page may hold what the engine holds by tag, give or take alignment, and no more', () => {
  const row = (name, last) => ({ name, last });
  assert.equal(destroyedAsReleased([row('gpu/page/fua scene VB', 18_700_000), row('gpu/mem/tag/fua scene VB', 18_700_000), row('gpu/page/Upload memory page', 1e8)]), '');
  assert.equal(destroyedAsReleased([row('gpu/page/fua material', 60_000)]), '');
  assert.equal(destroyedAsReleased([row('gpu/page/fua scene VB', 56_100_000), row('gpu/mem/tag/fua scene VB', 18_700_000)]),
    "the page held what the engine let go of: fua scene VB 54785 KB held against the engine's 18262 KB");
  assert.equal(destroyedAsReleased([]), 'no GPU readings');
});

test('a soak passes on the engine verdict and otherwise names what grew', () => {
  assert.equal(soakHeld({ pass: true, marks: 7, judged: 40, grew: [] }), '');
  const grew = [{ name: 'gpu/process_bytes', text: 'gpu/process_bytes grew 18.0 MB a cycle (90.0 MB over 5 cycles)' }, { name: 'mem/heap_bytes', text: 'mem/heap_bytes grew 1.0 MB a cycle (5.0 MB over 5 cycles)' }];
  assert.equal(soakHeld({ pass: false, marks: 7, judged: 40, grew }), 'kept growing with each repeat: gpu/process_bytes grew 18.0 MB a cycle (90.0 MB over 5 cycles); mem/heap_bytes grew 1.0 MB a cycle (5.0 MB over 5 cycles)');
  assert.match(soakHeld({ pass: false, marks: 7, judged: 40, grew, kept: ['fua material +1700 KB'] }), /; the page's WebGPU objects grew in: fua material \+1700 KB$/);
  assert.equal(soakHeld({ pass: false, marks: 2, judged: 0, grew: [] }), 'the soak judged nothing (2 marks, 0 counters)');
  assert.equal(soakHeld({}), 'the soak judged nothing (undefined marks, undefined counters)');
});

test('a sound has to start once, not again after it ends', () => {
  assert.equal(playedOnce(1), '');
  assert.equal(playedOnce(2), 'the sound started 2 times');
  assert.equal(playedOnce(0), 'the sound never started');
});

test('a sound of every format has to start', () => {
  assert.equal(everyFormatPlayed({ FLAC: 1, 'Ogg Vorbis': 2, WAV: 1 }), '');
  assert.equal(everyFormatPlayed({ FLAC: 0, 'Ogg Vorbis': 1, WAV: 0 }), 'nothing played in FLAC, WAV');
});

test('firing at the floor has to put a mark through the decal pass', () => {
  assert.equal(marked({ boxes: 3, draws: 1 }), '');
  assert.equal(marked({ boxes: 0, draws: 0 }), 'the decal pass drew no mark');
});

test('the canvas check fails on any zero size', () => {
  const zero = CHECKS.find((c) => c.name.startsWith('the canvas never'));
  assert.deepEqual(judge(zero, '[eval] 0'), { ok: true });
  assert.deepEqual(judge(zero, '[eval] 2'), { ok: false, reason: 'the canvas was sized to zero 2 times' });
});

test('a crash in a frame has to show, offer its report, stop the loop and reach the engine in its stack', () => {
  const good = { frames: 0, shown: 'checking a crash', offered: true, status: 'This build does not send crash reports; copy or save the report to share it.', stack: true };
  assert.equal(crashOffered(good), '');
  assert.equal(crashOffered({ ...good, shown: '' }), 'the page did not show the crash');
  assert.equal(crashOffered({ ...good, offered: false }), 'the page offered no report');
  assert.equal(crashOffered({ ...good, frames: 4 }), '4 frames ran after the crash');
  assert.equal(crashOffered({ ...good, stack: false }), "the report's stack has no frame in the engine");
  assert.equal(crashOffered({ ...good, status: 'The report was sent to the developers.' }), 'the page said: The report was sent to the developers.');
});

test('a sent report needs the engine to have told the page its game and setting, and the tracker its address', () => {
  const good = { release: 'ForkUnderA@v1', map: 'map01', files: ['fua_core.pk3', 'freedoom2.wad'], off: false, on: true, url: 'https://127.0.0.1/api/1/envelope/?sentry_key=checking&sentry_version=7', event: { level: 'fatal', files: 'fua_core.pk3, freedoom2.wad' }, status: 'The report was sent to the developers.' };
  assert.equal(reportSent(good), '');
  assert.equal(reportSent({ ...good, release: '' }), 'the engine told the page release "" and map "map01"');
  assert.equal(reportSent({ ...good, map: '' }), 'the engine told the page release "ForkUnderA@v1" and map ""');
  assert.equal(reportSent({ ...good, files: ['fua_core.pk3'] }), 'the engine told the page the files fua_core.pk3');
  assert.equal(reportSent({ ...good, off: true }), 'cl_crashreports did not reach the page (off true, on true)');
  assert.equal(reportSent({ ...good, on: false }), 'cl_crashreports did not reach the page (off false, on false)');
  assert.equal(reportSent({ ...good, url: '' }), 'no report was sent');
  assert.equal(reportSent({ ...good, url: 'https://elsewhere/' }), 'the report went to https://elsewhere/');
  assert.equal(reportSent({ ...good, event: null }), 'the report sent did not carry the game');
  assert.equal(reportSent({ ...good, event: { level: 'error', files: 'freedoom2.wad' } }), 'the report sent did not carry the game');
  assert.equal(reportSent({ ...good, event: { level: 'fatal', files: '' } }), 'the report sent did not carry the game');
  assert.equal(reportSent({ ...good, status: 'The report could not be sent' }), 'the page said: The report could not be sent');
});

test('the canvas is configured exactly once without a resize', () => {
  assert.equal(configuredOnce(1), '');
  assert.equal(configuredOnce(2), 'the canvas was configured 2 times');
  assert.equal(configuredOnce(0), 'the canvas was configured 0 times');
});

test('the game thread check needs tics on the thread and a sound from them', () => {
  assert.equal(threadedWithSound({ tics: 40, sounds: 3 }), '');
  assert.equal(threadedWithSound({ tics: 0, sounds: 3 }), 'no tic ran on the game thread');
  assert.equal(threadedWithSound({ tics: 40, sounds: 0 }), 'the shots fired on the game thread made no sound');
});

// [rc4l] A CI runner's browser rendered silence for every sound, so distance is judged only where a sound with no distance was heard.
test('distant shooters are judged only where a sound with no distance was heard', () => {
  assert.equal(heardAtDistance({ control: 0.3, peak: 0.2, contexts: [] }), '');
  assert.equal(heardAtDistance({ control: 0.0928, peak: 0.0475, contexts: [] }), '');
  assert.match(heardAtDistance({ control: 0.0928, peak: 0.02, contexts: [] }), /came out at 0.02 RMS/);
  assert.match(heardAtDistance({ control: 0.3, peak: 0, contexts: [] }), /shooters across the room came out at 0 RMS at most/);
  assert.match(heardAtDistance({ control: 0, peak: 0, contexts: [{ state: 'running', time: 3 }] }).skip, /made no sound at all/);
  const check = { until: 'x', expect: heardAtDistance };
  assert.deepEqual(judge(check, '[eval] {"control":0,"peak":0,"contexts":[]}'), { ok: true, skip: 'the page made no sound at all, a sound with no distance peaking at 0 RMS (audio [])' });
});

// [rc4l] A 32x32 frame as the page hands it back, base64 PNG, dark but for a bright square of side lit at the top left.
function frame(lit, level = 200) {
  const rgb = Buffer.alloc(32 * 32 * 3, 10);
  for (let y = 0; y < lit; y++) for (let x = 0; x < lit; x++) rgb.fill(level, (y * 32 + x) * 3, (y * 32 + x) * 3 + 3);
  return encodePNG(32, 32, rgb).toString('base64');
}

test("the light grid has to draw what no grid draws at full and at half scale, where the light showed at all, by the pointlight scenario's ceiling", () => {
  const lit = frame(16), dark = frame(0), half = frame(8);
  const at = (over) => [{ name: 'd600', grid: lit, none: lit, dark, halfGrid: half, halfNone: half, ...over }];
  assert.equal(gridMatches(at({})), '');
  assert.equal(gridMatches(at({ grid: dark })), `at d600 the light grid drew 44.531 away from no grid, over ${POINTLIGHT_BOXES.MAP01.frame.ceiling}`);
  const faint = frame(16, 10 + LIT_FLOOR - 1);
  assert.equal(gridMatches(at({ grid: faint, none: faint })), 'at d600 the light changed no block by more than 2.81, so it never drew');
  assert.equal(gridMatches(at({ halfGrid: dark })), `at d600 at half scale the light grid drew 10.391 away from no grid, over ${POINTLIGHT_BOXES.MAP01.frame.ceiling}`);
  assert.equal(gridMatches(at({ halfGrid: lit, halfNone: lit })), 'at d600 the half-scale frame matched the full one, so it never drew below full scale');
});

test("the light grid check plays the pointlight scenario's hall from its vantages", () => {
  const check = CHECKS.find((c) => c.name.startsWith('a distant light'));
  assert.ok(check.firefox);
  assert.equal(check.query, 'file=fua-pointlight.wad&map=MAP01');
  assert.match(check.init, /"fua-pointlight\.wad"/);
  assert.deepEqual(LIGHT_VANTAGES.map((v) => v.name), ['d600', 'd1500']);
  for (const v of LIGHT_VANTAGES) assert.match(check.evaluate, new RegExp(`"name":"${v.name}","x":${v.at.x},"y":${v.at.y}`));
});

test("a check with a query of its own opens the run's page with it in place of the run's", () => {
  assert.equal(checkUrl('http://127.0.0.1:8/?map=MAP01', {}), 'http://127.0.0.1:8/?map=MAP01');
  assert.equal(checkUrl('http://127.0.0.1:8/?map=MAP01', { query: 'file=a.wad&map=MAP02' }), 'http://127.0.0.1:8/?file=a.wad&map=MAP02');
});

test('Firefox runs only the checks marked for it, and Chrome runs every one', () => {
  assert.equal(notIn('chrome', {}), '');
  assert.equal(notIn('firefox', { firefox: true }), '');
  assert.equal(notIn('firefox', {}), 'it needs what only the Chrome driver does');
});

test('the frame limit holds the page near 16.7 ms at 60 and lets it run faster without', () => {
  assert.equal(frameLimited({ held: 28.6, free: 2.08 }), '');
  assert.equal(frameLimited({ held: 28.6, free: 16.7 }), '');
  assert.equal(frameLimited({ held: 16.7, free: 16.7 }), 'vid_maxfps 35 left frames 16.7 ms apart');
  assert.equal(frameLimited({ held: -1, free: 2.08 }), 'vid_maxfps 35 left frames -1 ms apart');
  assert.equal(frameLimited({ held: 28.6, free: 28.6 }), 'with no limit frames were 28.6 ms apart');
  assert.equal(frameLimited({ held: 28.6, free: -1 }), 'with no limit frames were -1 ms apart');
});

test('dynamic resolution in the page is judged at rest, under load, after it, and through the console and a blur', () => {
  const good = { idle: 1, loaded: 0.5, after: 1, consoleHeld: true, blurHeld: true };
  assert.equal(dynresFollows(good), '');
  assert.equal(dynresFollows({ ...good, idle: 0.75 }), 'it drew at 0.75 with no load');
  assert.equal(dynresFollows({ ...good, loaded: 1 }), 'it drew at 1 under GPU load');
  assert.equal(dynresFollows({ ...good, loaded: -1 }), 'it drew at -1 under GPU load');
  assert.equal(dynresFollows({ ...good, after: 0.25 }), 'it stayed at 0.25 once the load ended');
  assert.equal(dynresFollows({ ...good, consoleHeld: false }), 'it read frames with the console up');
  assert.equal(dynresFollows({ ...good, blurHeld: false }), 'it read frames with the window out of focus');
});

test('a browser build tints but neither records replays nor checks for updates', () => {
  const ok = { tint: '40', replay: 'false', replayAvailable: 'false', updates: 'false' };
  assert.equal(browserOptions(ok), '');
  assert.match(browserOptions({ ...ok, tint: null }), /damage tint cannot be changed/);
  assert.match(browserOptions({ ...ok, replay: 'true' }), /instant replay reads true/);
  assert.match(browserOptions({ ...ok, replayAvailable: 'true' }), /available true/);
  assert.match(browserOptions({ ...ok, updates: 'true' }), /choosable true/);
});

test('leaving the page stores the config and prints nothing', () => {
  assert.equal(storedQuietly({ stored: true, said: '' }), '');
  assert.equal(storedQuietly({ stored: false, said: '' }), 'the store failed');
  assert.equal(storedQuietly({ stored: true, said: 'Config saved.\n' }), 'the console printed "Config saved."');
});

test('the snapshot selftest passes on its PASS line and fails naming the decode hash', () => {
  const pass = 'fua_snap_selftest: decode hash e56e24e793833a3e\n'
    + 'fua_snap_selftest: PASS (5 blocks: x)\n';
  assert.equal(selftestPassed(pass), '');
  assert.equal(selftestPassed('fua_snap_selftest: decode hash e56e24e793833a3e\n'),
    'the selftest printed no verdict');
  const fail = ['fua_snap_selftest: decode hash 49b8000fd911d147',
    'selftest: decode hash 49b8000fd911d147, wanted e56e24e793833a3e: this build',
    'fua_snap_selftest: FAIL (1) over 5 blocks: x', ''].join('\n');
  assert.equal(selftestPassed(fail), fail.trim().split('\n').join('; '));
  assert.ok(CHECKS.find((c) => c.name.startsWith('the snapshot selftest')));
});

test('lightTableSends names a table never sent and surfaces sent again', () => {
  assert.equal(lightTableSends({ pieceCopies: 0, tableCopies: 35 }), '');
  assert.match(lightTableSends({ pieceCopies: 0, tableCopies: 0 }), /sector light table was sent 0.0 times a second/);
  assert.match(lightTableSends({ pieceCopies: 70, tableCopies: 35 }), /surface records were sent 70.0 times a second/);
});

test('the loading screen needs its logo and the whole name', () => {
  const good = { loaded: true, name: 'ForkUnderA', said: 'Launching FUA...' };
  assert.equal(splashReady(good), '');
  assert.equal(splashReady({ ...good, loaded: false }), 'the logo did not load');
  assert.equal(splashReady({ ...good, name: 'ForkUnder' }), 'the name reads ForkUnder');
  assert.equal(splashReady({ ...good, said: 'Loading…' }), 'the screen said Loading… while the engine started');
});

test('a player sees the footer links and none of the page tools', () => {
  const commit = '0123456789abcdef0123456789abcdef01234567';
  const good = { tools: false, discord: true, link: 'https://discord.gg/katKpQMYMe', source: true, sourceLink: `https://github.com/rc4l/ForkUnderA/tree/${commit}`, license: true, licenseLink: 'https://github.com/rc4l/ForkUnderA/blob/main/LICENSE.txt' };
  assert.equal(pageTrimmed(good), '');
  assert.equal(pageTrimmed({ ...good, tools: true }), 'the page tools are showing');
  assert.equal(pageTrimmed({ ...good, discord: false }), 'the Discord link is hidden');
  assert.equal(pageTrimmed({ ...good, link: 'https://example.com/' }), 'the Discord link goes to https://example.com/');
  assert.equal(pageTrimmed({ ...good, source: false }), 'the Source link is hidden');
  assert.equal(pageTrimmed({ ...good, sourceLink: 'https://github.com/rc4l/ForkUnderA/tree/main' }), 'the Source link goes to https://github.com/rc4l/ForkUnderA/tree/main');
  assert.equal(pageTrimmed({ ...good, license: false }), 'the License link is hidden');
  assert.equal(pageTrimmed({ ...good, licenseLink: 'https://example.com/' }), 'the License link goes to https://example.com/');
});

// [rc4l] A mistyped option is ignored in silence, as `focus` for `focused` once was, so a check that thinks it set one proves nothing.
test('every check uses only options the runner reads', () => {
  const known = new Set(['name', 'evaluate', 'until', 'expect', 'expectShot', 'query', 'init', 'shot', 'download', 'deviceError', 'focused', 'autoplay', 'firefox', 'state']);
  for (const c of CHECKS) for (const key of Object.keys(c)) assert.ok(known.has(key), `${c.name}: ${key}`);
});

test('a run with no match says when the page hung', () => {
  assert.equal(judge({ until: 'x' }, null).reason, 'no line matched /x/');
  assert.match(judge({ until: 'x' }, null, null, ['[hung] the page stopped answering']).reason, /the page stopped answering/);
});

test('the pop-up takes the right version of the file and no other', () => {
  const good = { title: 'This game recommends doom2.wad', first: 'Play with Freedoom!', refused: 'doom2.wad is an incompatible version.', still: 'Play with Freedoom!', ready: 'Play Now!', hidden: true, doom2: true };
  assert.equal(iwadTaken(good), '');
  assert.equal(iwadTaken({ ...good, title: '' }), 'it said ""');
  assert.equal(iwadTaken({ ...good, first: 'Play Now!' }), 'its button read "Play Now!" with nothing added');
  assert.equal(iwadTaken({ ...good, still: 'Play Now!' }), 'another version gave "doom2.wad is an incompatible version." and the button "Play Now!"');
  assert.equal(iwadTaken({ ...good, refused: '' }), 'another version gave "" and the button "Play with Freedoom!"');
  assert.equal(iwadTaken({ ...good, ready: 'Play with Freedoom!' }), 'its button read "Play with Freedoom!" with the right file added');
  assert.equal(iwadTaken({ ...good, doom2: false }), 'the engine started without the file');
});

test('a file added before starts the game with no pop-up', () => {
  assert.equal(iwadKept({ hidden: true, doom2: true }), '');
  assert.equal(iwadKept({ hidden: false, doom2: true }), 'the pop-up was up once the engine had started');
  assert.equal(iwadKept({ hidden: true, doom2: false }), 'the engine started without the file');
});

test('a page plays Freedoom only where it lets it stand in', () => {
  const needs = { title: 'This game needs doom2.wad', button: 'Play Now!', off: true };
  assert.equal(fileNeeded(needs), '');
  assert.equal(fileNeeded({ ...needs, title: 'This game recommends doom2.wad' }), 'it said "This game recommends doom2.wad"');
  assert.equal(fileNeeded({ ...needs, off: false }), 'its button read "Play Now!" and was on');
  assert.equal(fileNeeded({ ...needs, button: 'Play' }), 'its button read "Play" and was off');
  assert.equal(freedoomPlayed({ hidden: true, doom2: false }), '');
  assert.equal(freedoomPlayed({ hidden: false, doom2: false }), 'the pop-up was up once the engine had started');
  assert.equal(freedoomPlayed({ hidden: true, doom2: true }), 'the engine had a doom2.wad nobody added');
});

test("a page's files are saved as they arrive, with the game held until the pop-up closes", () => {
  const went = { rows: ['doom2.wad', 'link.wad'], asked: true, early: ['link.wad'], begun: false, saved: [{ name: 'link.wad', size: 12 }, { name: 'doom2.wad', size: 9 }], off: true, started: true };
  assert.equal(wadsRetrieved(went), '');
  assert.equal(wadsRetrieved({ ...went, rows: ['link.wad'] }), 'it listed link.wad');
  assert.equal(wadsRetrieved({ ...went, asked: false }), 'a file still on its way did not wait for it');
  assert.equal(wadsRetrieved({ ...went, early: [] }), 'a file asked for on its way saved nothing');
  assert.equal(wadsRetrieved({ ...went, begun: true }), 'the game started behind it');
  assert.equal(wadsRetrieved({ ...went, saved: [{ name: 'link.wad', size: 0 }] }), 'it saved link.wad (0)');
  assert.equal(wadsRetrieved({ ...went, off: false }), 'its button stayed on with everything saved');
  assert.equal(wadsRetrieved({ ...went, started: false }), 'the game did not start once it was closed');
});

test("the player's folder feeds a download and keeps one", () => {
  const said = 'Downloading mymod.wad from your folder (source 1 of 9)\nDownloaded mymod.wad.\n';
  assert.equal(folderUsed({ said, files: ['mymod.wad', 'fetched.pk3'] }), '');
  assert.equal(folderUsed({ said, files: ['mymod.wad'] }), 'the folder held mymod.wad after a download');
  assert.equal(folderUsed({ said: 'Downloaded mymod.wad.', files: [] }), 'the download did not look in the folder first');
  assert.equal(folderUsed({ said: said.split('\n')[0], files: [] }), 'the mod in the folder did not reach the engine');
});

test("a mod on the page's own site is downloaded from it", () => {
  const got = { said: 'Downloaded sitemod.wad.', asked: ['http://127.0.0.1/wads/sitemod.wad'], size: 12 };
  assert.equal(siteUsed(got), '');
  assert.equal(siteUsed({ ...got, asked: [] }), "the page's site was not asked for the mod");
  assert.equal(siteUsed({ ...got, said: '' }), "the mod on the page's site did not reach the engine");
  assert.equal(siteUsed({ ...got, size: 0 }), 'the engine was given 0 of its 12 bytes');
});

test('a link to a server that is not there names its experience, loads its file and says why it failed', () => {
  const link = { title: 'Test Link', shown: 'Test Link', loaded: true, said: 'The server did not answer.' };
  assert.equal(linkFailed(link), '');
  assert.equal(linkFailed({ ...link, title: 'ForkUnderA' }), 'the page was titled "ForkUnderA" and showed "Test Link"');
  assert.equal(linkFailed({ ...link, shown: '' }), 'the page was titled "Test Link" and showed ""');
  assert.equal(linkFailed({ ...link, loaded: false }), "the engine did not load the experience's file");
  assert.equal(linkFailed({ ...link, said: undefined }), 'the engine never said why the join failed');
});
