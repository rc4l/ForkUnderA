#!/usr/bin/env node
// [rc4l] The browser build's checks in headless Chrome, in order on one profile (or those marked firefox in Firefox): it boots and draws, and a setting survives quitting, leaving and reloading the page.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { serveLocally } from './serve.mjs';
import { HUNG, gpuLogLines, removeQuietly } from './smoke.mjs';
import { smokeIn } from './firefox.mjs';
import { CONSOLE_AFTER, WATCH_SOUNDS, WATCH_TEXTURES, WATCH_LEVEL, WATCH_GPU_CALLS, HEAR_CONSOLE, PIECE_S, GRAB_FRAME, inPage, pause, serveData, soakInPage } from './page.mjs';
import { decodePNG, decodePNGBytes, boxDiff, boxDiffMax, boxStats, px } from '../fuactl/src/pngcore.mjs';
import { buildPointlightWad, VANTAGES as POINTLIGHT_VANTAGES, BOXES as POINTLIGHT_BOXES } from '../fuactl/scenarios/pointlight.mjs';
import { buildLightTableWad, VANTAGES as LIGHTTABLE_VANTAGES } from '../fuactl/scenarios/lighttable.mjs';

// [rc4l] Counts the animation frames the page asks for from here on, which stop when the engine's loop does.
const COUNT_FRAMES = `let frames = 0;
      const raf = window.requestAnimationFrame.bind(window);
      window.requestAnimationFrame = (f) => { frames++; return raf(f); };`;

// [rc4l] How loud the shooters must come out against the sound with no distance: the bug left them silent, and their own peak follows which of them fire and when, so an absolute 0.05 failed a CI run at 0.0475 against 0.0928.
export const HEARD_SHARE = 0.25;

// [rc4l] The line smoke prints an evaluation's result on.
const EVAL = '^\\[eval\\]';

// [rc4l] The page's line once the engine's screenshot has been downloaded.
const DOWNLOADED = '^\\[log\\] Downloading Screenshot_.*\\.png$';

// [rc4l] Why a screenshot shows no game, or '': the canvas above the page's footer black or one flat colour.
export function blankGame(img) {
  const s = boxStats(img, [0.05, 0.05, 0.95, 0.8]);
  if (s.mean < 10) return `the game is black (mean ${s.mean.toFixed(1)})`;
  if (s.hi - s.lo < 40) return `the game is one flat colour (${s.lo.toFixed(0)}..${s.hi.toFixed(0)})`;
  return '';
}

// [rc4l] Why a player's page is wrong, or '': its tools showing, or the Discord, Source or License link gone or pointing elsewhere.
export function pageTrimmed({ tools, discord, link, source, sourceLink, license, licenseLink }) {
  if (tools) return 'the page tools are showing';
  if (!discord) return 'the Discord link is hidden';
  if (!link.startsWith('https://discord.gg/')) return `the Discord link goes to ${link}`;
  if (!source) return 'the Source link is hidden';
  if (!/^https:\/\/github\.com\/rc4l\/ForkUnderA\/tree\/[0-9a-f]{40}$/.test(sourceLink)) return `the Source link goes to ${sourceLink}`;
  if (!license) return 'the License link is hidden';
  if (!licenseLink.endsWith('/LICENSE.txt')) return `the License link goes to ${licenseLink}`;
  return '';
}

// [rc4l] Why the loading screen is wrong, or '': its logo did not load, its chunks do not read as the name, or it did not say the engine was starting.
export function splashReady({ loaded, name, said }) {
  if (!loaded) return 'the logo did not load';
  if (name !== 'ForkUnderA') return `the name reads ${name}`;
  if (said !== 'Launching FUA...') return `the screen said ${said} while the engine started`;
  return '';
}

// [rc4l] Why the sound check failed, or '': the engine's audio contexts held until a click (a page may not play before one), all ran after it, and buffers went on playing (the level's music streams them).
export function soundStarts({ before, after, played }) {
  if (!after.length) return 'the engine made no audio context';
  if (!before.includes('suspended')) return `the sound did not wait for a click (${before.join(', ')})`;
  if (after.some((s) => s !== 'running')) return `the sound stayed ${after.join(', ')} after a click`;
  if (!played) return 'nothing played in the six seconds after the click';
  return '';
}

// [rc4l] Why a save's picture is wrong, or '': the save missing, still the 1x1 placeholder it is written with before the picture comes back, or one flat colour (a read of bytes not yet there).
export function savePicture({ found, width, height, range }) {
  if (!found) return 'the save was not written';
  if (width <= 1 || height <= 1) return `the save kept its placeholder picture (${width}x${height})`;
  if (range < 40) return `the save's picture is one flat colour (range ${range})`;
  return '';
}

// [rc4l] Why a save did not come back, or '': the file gone after the reload, or the engine refusing it.
export function saveLoads({ found, said }) {
  if (!found) return 'the save was gone after the reload';
  const refusal = /(could not|couldn't|not a valid|different version|cannot).*/i.exec(said);
  return refusal ? `loading it said: ${refusal[0].trim()}` : '';
}

// [rc4l] Why a resized page shows the frame wrongly, or '': its pure green crosshair missing, or away from the middle, as a frame drawn at the old size and cut to the new one put it.
export function crosshairCentred(img) {
  let n = 0, sx = 0, sy = 0;
  for (let y = 0; y < img.h; y++)
    for (let x = 0; x < img.w; x++) {
      const [r, g, b] = px(img, x, y);
      if (g > 200 && r < 80 && b < 80) { n++; sx += x; sy += y; }
    }
  if (!n) return 'no crosshair in the frame';
  const cx = sx / n / img.w;
  return Math.abs(cx - 0.5) > 0.05 ? `the crosshair is at ${Math.round(cx * 100)}% across, not the middle` : '';
}

// [rc4l] The first error the WebGPU device reported (the page logs each one) as a reason, or ''; any one fails a check, since a refused binding stops drawing for good.
export function gpuError(lines) {
  const line = lines.find((l) => l.includes('WebGPU error:'));
  return line ? `the device reported: ${line.slice(line.indexOf('WebGPU error:') + 'WebGPU error:'.length).replace(/\s+/g, ' ').trim().slice(0, 300)}` : '';
}

// [rc4l] Why the canvas was configured wrongly, or '': never, or again after the first time with nothing resized.
export function configuredOnce(n) {
  return n === 1 ? '' : `the canvas was configured ${n} times`;
}

// [rc4l] The pointlight scenario's hall, as the light grid check serves it to the page.
const POINTLIGHT_WAD = 'fua-pointlight.wad';
const LIGHTTABLE_WAD = 'fua-lighttable.wad';

// [rc4l] The pointlight scenario's vantages the browser frames, its nearest and a middle one, since each frame takes seconds under software WebGPU (--software) and the scenario covers the rest.
export const LIGHT_VANTAGES = POINTLIGHT_VANTAGES.filter((v) => ['d600', 'd1500'].includes(v.name));

// [rc4l] How much one block of the frame must change with the light on for the comparison to mean anything.
export const LIT_FLOOR = 4;

// [rc4l] Why the light grid check failed, or '': at each vantage the light changed the frame, and the grid drew what no grid draws at full scale and at half (which must differ from full), judged as the pointlight scenario judges it.
export function gridMatches(at) {
  const { box, ceiling } = POINTLIGHT_BOXES.MAP01.frame;
  for (const { name, grid, none, dark, halfGrid, halfNone } of at) {
    const [g, n, d, hg, hn] = [grid, none, dark, halfGrid, halfNone].map((b64) => decodePNGBytes(Buffer.from(b64, 'base64')));
    const lit = boxDiffMax(n, d, box);
    if (!(lit >= LIT_FLOOR)) return `at ${name} the light changed no block by more than ${lit.toFixed(2)}, so it never drew`;
    const off = boxDiff(g, n, box);
    if (!(off <= ceiling)) return `at ${name} the light grid drew ${off.toFixed(3)} away from no grid, over ${ceiling}`;
    const halfOff = boxDiff(hg, hn, box);
    if (!(halfOff <= ceiling)) return `at ${name} at half scale the light grid drew ${halfOff.toFixed(3)} away from no grid, over ${ceiling}`;
    if (!(boxDiff(hn, n, box) > 0)) return `at ${name} the half-scale frame matched the full one, so it never drew below full scale`;
  }
  return '';
}

// [rc4l] Why firing at the floor went wrong, or '': the decal pass drawing no mark, which would leave it untried.
// [rc4l] Why the sector light table went wrong in the page, or '': its entries never sent while the rooms' light changed, or surface records sent again for changes it should carry, each a second.
export function lightTableSends({ pieceCopies, tableCopies }) {
  if (!(tableCopies > 1)) return `the sector light table was sent ${Number(tableCopies).toFixed(1)} times a second, so the rooms' light did not change or did not reach it`;
  if (!(pieceCopies < 2)) return `surface records were sent ${Number(pieceCopies).toFixed(1)} times a second for light changes the table should carry`;
  return '';
}

export function marked({ draws }) {
  return draws > 0 ? '' : 'the decal pass drew no mark';
}

// [rc4l] Why vid_maxfps went wrong in the page, or '': frames at the lowest limit, 35, not some 28.6 ms apart, or no faster without it, which 35 shows whatever the display, where a limit of 60 cannot on a 60 Hz one.
export function frameLimited({ held, free }) {
  if (!(held >= 27 && held <= 30.5)) return `vid_maxfps 35 left frames ${held} ms apart`;
  if (!(free > 0 && free < 25)) return `with no limit frames were ${free} ms apart`;
  return '';
}

// [rc4l] Why dynamic resolution went wrong in the page, or '': below full scale with no load, at full scale under GPU load, not back once it ended, or reading frames with the console up or the window out of focus.
export function dynresFollows({ idle, loaded, after, consoleHeld, blurHeld }) {
  if (idle !== 1) return `it drew at ${idle} with no load`;
  if (!(loaded > 0 && loaded < 1)) return `it drew at ${loaded} under GPU load`;
  if (after !== 1) return `it stayed at ${after} once the load ended`;
  if (!consoleHeld) return 'it read frames with the console up';
  if (!blurHeld) return 'it read frames with the window out of focus';
  return '';
}

// [rc4l] Why leaving the page went wrong, or '': the store failing, or the console told of it, as it was each time the page was hidden.
// [rc4l] Why the options a browser build holds were wrong, or '': damage tint, which it draws, could not be changed, or instant replay or the update check, which it cannot do, were not off and greyed out.
export function browserOptions({ tint, replay, replayAvailable, updates }) {
  if (tint !== '40') return `cl_damagetint read ${tint} after setting it to 40, so damage tint cannot be changed`;
  if (replayAvailable !== 'false' || replay !== 'false') return `instant replay reads ${replay}, available ${replayAvailable}, in a build that cannot record`;
  if (updates !== 'false') return `the update check reads choosable ${updates} in a page that is its own update`;
  return '';
}

// [Kaori-Chani] Why the snapshot selftest failed in the page, or '': no verdict, or its FAIL
// line with the decode hash lines before it.
export function selftestPassed(said) {
  if (!/fua_snap_selftest: (PASS|FAIL)/.test(said)) return 'the selftest printed no verdict';
  if (/fua_snap_selftest: PASS/.test(said)) return '';
  const named = said.split('\n')
    .filter((l) => /selftest: decode hash|fua_snap_selftest: FAIL/.test(l));
  return named.map((l) => l.trim()).join('; ');
}

export function storedQuietly({ stored, said }) {
  if (stored !== true) return 'the store failed';
  return /Config saved/.test(said) ? 'the console printed "Config saved."' : '';
}

// [rc4l] Why a crash in a frame was handled wrongly, or '': not shown, no report offered, the loop going on, a report with no frame in the engine, or a build that may not send saying otherwise.
export function crashOffered({ frames, shown, offered, status, stack }) {
  if (!shown.includes('checking a crash')) return 'the page did not show the crash';
  if (!offered) return 'the page offered no report';
  if (frames) return `${frames} frames ran after the crash`;
  if (!stack) return "the report's stack has no frame in the engine";
  return /does not send/.test(status) ? '' : `the page said: ${status}`;
}

// [rc4l] Why a game that can no longer draw was handled wrongly, or '': not shown as out of memory, no report offered, or the loop going on.
export function stoppedOffered({ frames, shown, offered }) {
  if (!shown.includes('out of graphics memory')) return `the page showed "${shown}"`;
  if (!offered) return 'the page offered no report';
  return frames ? `${frames} frames ran after it` : '';
}

// [rc4l] Why a sound played wrongly, or '': never started, or started again after it ended.
export function playedOnce(n) {
  return n === 1 ? '' : n ? `the sound started ${n} times` : 'the sound never started';
}

// [rc4l] Why a format made no sound, or '': each format's command and how many sounds it started.
export function everyFormatPlayed(started) {
  const silent = Object.keys(started).filter((format) => !started[format]);
  return silent.length ? `nothing played in ${silent.join(', ')}` : '';
}

// [rc4l] Why the game thread's check failed, or '': no tic ran on its own thread, or none of the shots it fired made a sound.
export function threadedWithSound({ tics, sounds }) {
  return !tics ? 'no tic ran on the game thread' : !sounds ? 'the shots fired on the game thread made no sound' : '';
}

// [rc4l] Why resizing held more of the GPU than one size does, or '': more screen-sized textures alive than before, past one more set of the screen's targets.
export function heldOnce({ before, after }) {
  return after - before > 6 ? `${after - before} more screen-sized textures were held after the resizes (${before} before)` : '';
}

// [rc4l] Why repeating an action kept memory, or '': the engine's soak verdict (fua_soak), which judges every count of bytes, objects, handles and threads it reads.
export function soakHeld({ pass, marks, judged, grew, kept }) {
  if (pass) return '';
  const labels = kept && kept.length ? `; the page's WebGPU objects grew in: ${kept.join(', ')}` : '';
  return grew && grew.length ? `kept growing with each repeat: ${grew.map((g) => g.text).join('; ')}${labels}` : `the soak judged nothing (${marks} marks, ${judged} counters)`;
}

// [rc4l] Why the page held more of a tag than the engine (fua_stats json gpu/), or '': a buffer or texture the engine let go of and never destroyed, waiting on the garbage collector.
export function destroyedAsReleased(rows) {
  const value = new Map(rows.map((r) => [r.name, r.last]));
  const extra = [];
  for (const r of rows) {
    if (!r.name.startsWith('gpu/page/fua')) continue;
    const engine = value.get('gpu/mem/tag/' + r.name.slice('gpu/page/'.length)) ?? 0;
    if (r.last > engine * 1.1 + 65536) extra.push(`${r.name.slice('gpu/page/'.length)} ${Math.round(r.last / 1024)} KB held against the engine's ${Math.round(engine / 1024)} KB`);
  }
  if (!rows.length) return 'no GPU readings';
  return extra.length ? `the page held what the engine let go of: ${extra.join('; ')}` : '';
}

// [rc4l] Why a report did not reach the tracker with its game, or '': the engine not telling the page its release, map, files or setting, or the report missing, misaddressed or without the game.
export function reportSent({ release, map, files, off, on, url, event, status }) {
  if (!release || !map) return `the engine told the page release "${release}" and map "${map}"`;
  if (!files.includes('freedoom2.wad')) return `the engine told the page the files ${files.join(', ')}`;
  if (off !== false || on !== true) return `cl_crashreports did not reach the page (off ${off}, on ${on})`;
  if (url !== 'https://127.0.0.1/api/1/envelope/?sentry_key=checking&sentry_version=7') return url ? `the report went to ${url}` : 'no report was sent';
  if (!event || event.level !== 'fatal' || !event.files.includes('freedoom2.wad')) return 'the report sent did not carry the game';
  return /was sent/.test(status) ? '' : `the page said: ${status}`;
}

// [rc4l] An error thrown inside the engine's frame, as a WebGPU call refusing a buffer throws one: the page's screenshot hook, which the frame calls, made to throw, then a screenshot asked for.
const CRASH_IN_FRAME = `Module.fuaCaptureFrame = () => { throw new RangeError('checking a crash'); };
      Module.fuaCommand('screenshot');`;

// [rc4l] Waits for the page's report of a crash, then holds its status line and the reporter's last report.
const READ_REPORT = `const status = document.getElementById('report-status');
      for (let i = 0; i < 50 && (document.getElementById('error').hidden || status.textContent.startsWith('Preparing')); i++) ${pause(100)}
      const last = Module.fuaCrashReporter.last();`;

// [rc4l] Counts the times the page's canvas is sized to zero, as SDL does to the canvas of a window it destroys.
const COUNT_ZERO_CANVAS = `window.fuaZeroCanvas = 0;
  for (const k of ['width', 'height']) {
    const d = Object.getOwnPropertyDescriptor(HTMLCanvasElement.prototype, k);
    Object.defineProperty(HTMLCanvasElement.prototype, k, { configurable: true, get: d.get, set(v) { if (this.id === 'canvas' && !Number(v)) window.fuaZeroCanvas++; d.set.call(this, v); } });
  }`;

// [rc4l] The pop-up's checks have no commercial IWAD to give it, so to their page Freedoom's own bytes are the listed version of doom2.wad.
const FREEDOOM_COUNTS = `{
    const real = window.fetch.bind(window);
    window.fetch = async (url, options) => {
      const res = await real(url, options);
      if (!String(url).endsWith('data/iwads.json')) return res;
      const lists = await res.json();
      const bytes = await (await real('data/freedoom2.wad')).arrayBuffer();
      const sum = await crypto.subtle.digest('SHA-256', bytes);
      lists.versions['doom2.wad'] = [[...new Uint8Array(sum)].map((b) => b.toString(16).padStart(2, '0')).join('')];
      return new Response(JSON.stringify(lists));
    };
  }`;

// [rc4l] Page code for the pop-up: until(f) waits for f to hold, its text and buttons, a file given as if chosen, and what the engine started on.
const POPUP = `const box = document.getElementById('iwad');
    const until = async (f) => { for (let i = 0; i < 600 && !f(); i++) ${pause(100)} return f(); };
    const of = (s) => (box.querySelector(s) || {}).textContent || '';
    const press = (text) => [...box.querySelectorAll('button')].find((b) => b.textContent === text).click();
    const give = (bytes, name) => {
      const held = new DataTransfer();
      held.items.add(new File([bytes], name));
      const input = box.querySelector('input');
      input.files = held.files;
      input.dispatchEvent(new Event('change'));
    };
    const started = async () => { await until(() => window.Module && Module.fuaCommand); ${pause(2000)} return { hidden: box.hidden, doom2: Module.FS.analyzePath('/doom2.wad').exists }; };`;

// [rc4l] Why the pop-up went wrong, or '': what it asked for, another version let through, the right one not turning the button green, or the engine starting without it.
export function iwadTaken({ title, first, refused, still, ready, hidden, doom2 }) {
  if (title !== 'This game recommends doom2.wad') return `it said "${title}"`;
  if (first !== 'Play with Freedoom!') return `its button read "${first}" with nothing added`;
  if (refused !== 'doom2.wad is an incompatible version.' || still !== first) return `another version gave "${refused}" and the button "${still}"`;
  if (ready !== 'Play Now!') return `its button read "${ready}" with the right file added`;
  return iwadKept({ hidden, doom2 });
}

// [rc4l] Why a visit after the file was added went wrong, or '': the pop-up up again, or the engine without the file.
export function iwadKept({ hidden, doom2 }) {
  if (!hidden) return 'the pop-up was up once the engine had started';
  return doom2 ? '' : 'the engine started without the file';
}

// [rc4l] The page's downloads kept in window.fuaSaved, as { name, size }, in place of being saved.
const WATCH_SAVES = `window.fuaSaved = []; HTMLAnchorElement.prototype.click = function () { const { download: name, href } = this; fetch(href).then((r) => r.blob()).then(({ size }) => window.fuaSaved.push({ name, size })); };`;

// [rc4l] A file from a data: address held back until window.fuaLetGo().
const HOLD_FILE = `{ const real = window.fetch, held = new Promise((go) => { window.fuaLetGo = go; }); window.fetch = async (url, ...more) => { if (String(url).startsWith('data:')) await held; return real(url, ...more); }; }`;

// [rc4l] Why "View WADs" opened while the page loads went wrong, or '': its files, one asked for early not saved on its own, the game starting behind it, or not once it was closed.
export function wadsRetrieved({ rows, asked, early, begun, saved, off, started }) {
  if (rows.join() !== 'doom2.wad,link.wad') return `it listed ${rows.join(', ')}`;
  if (!asked) return 'a file still on its way did not wait for it';
  if (early.join() !== 'link.wad') return `a file asked for on its way saved ${early.join(', ') || 'nothing'}`;
  if (begun) return 'the game started behind it';
  if (saved.map((f) => `${f.name} ${f.size > 0}`).join() !== 'link.wad true,doom2.wad true') return `it saved ${saved.map((f) => `${f.name} (${f.size})`).join(', ')}`;
  if (!off) return 'its button stayed on with everything saved';
  return started ? '' : 'the game did not start once it was closed';
}

// [rc4l] Why a page that lets no Freedoom stand in went wrong, or '': its words, or a button that could be pressed with nothing added.
export function fileNeeded({ title, button, off }) {
  if (title !== 'This game needs doom2.wad') return `it said "${title}"`;
  return off && button === 'Play Now!' ? '' : `its button read "${button}" and was ${off ? 'off' : 'on'}`;
}

// [rc4l] Why playing Freedoom from the pop-up went wrong, or '': the pop-up staying up, or the engine given a file no one added.
export function freedoomPlayed({ hidden, doom2 }) {
  if (!hidden) return 'the pop-up was up once the engine had started';
  return doom2 ? 'the engine had a doom2.wad nobody added' : '';
}

// [rc4l] Writes an experience (web/experience.js) into the page before its scripts run, as a site made for one does.
const madeFor = (experience) => `new MutationObserver((_, watch) => {
    if (!document.body) return;
    watch.disconnect();
    document.body.prepend(Object.assign(document.createElement('script'), { type: 'application/json', id: 'experience', textContent: ${JSON.stringify(JSON.stringify(experience))} }));
  }).observe(document, { childList: true, subtree: true });`;

// [rc4l] Why a link to a server that is not there went wrong, or '': the page not named for its experience, its file not loaded, or no word of why the join failed.
export function linkFailed({ title, shown, loaded, said }) {
  if (title !== 'Test Link' || shown !== 'Test Link') return `the page was titled "${title}" and showed "${shown}"`;
  if (!loaded) return 'the engine did not load the experience\'s file';
  return said ? '' : 'the engine never said why the join failed';
}

// [rc4l] Why the player's folder did not feed a download, or '': the mod in it not copied to the engine from there, or a finished download not saved in it.
export function folderUsed({ said, files }) {
  if (!/Downloading mymod\.wad from your folder/.test(said)) return 'the download did not look in the folder first';
  if (!/Downloaded mymod\.wad/.test(said)) return 'the mod in the folder did not reach the engine';
  return files.includes('fetched.pk3') ? '' : `the folder held ${files.join(', ')} after a download`;
}

// [rc4l] Why a WAD on the page's own site did not come from it, or '': the site not asked, or its copy not all there.
export function siteUsed({ said, asked, size }) {
  if (!asked.some((url) => url.endsWith('/wads/sitemod.wad'))) return 'the page\'s site was not asked for the mod';
  if (!/Downloaded sitemod\.wad/.test(said)) return 'the mod on the page\'s site did not reach the engine';
  return size === 12 ? '' : `the engine was given ${size} of its 12 bytes`;
}

export const CHECKS = [
  // [rc4l] Judged from the engine's screenshot, which the page downloads from the canvas just after a frame, since a browser's WebGPU reads nothing back at once; headless Chrome on Linux composites no WebGPU canvas into a screenshot of the page.
  {
    name: 'boots and draws MAP01, and a screenshot downloads the frame',
    evaluate: inPage(`${pause(3000)} Module.fuaCommand('screenshot');`),
    until: DOWNLOADED,
    download: true,
    expectShot: blankGame,
  },
  // [Kaori-Chani] Mid-game, as a player runs it: the game's hooks are in by then, which a selftest
  // at startup never meets, so a run that stopped holding them aside fails here.
  {
    name: 'the snapshot selftest passes mid-game with the pinned decode hash',
    evaluate: inPage(`${pause(3000)}
      const log = document.getElementById('console'), before = log.textContent.length;
      Module.fuaCommand('fua_snap_selftest');
      let said = '';
      for (let i = 0; i < 50 && !/fua_snap_selftest: (PASS|FAIL)/.test(said); i++) {
        ${pause(200)}
        said = log.textContent.slice(before);
      }
      return said;`),
    until: EVAL,
    expect: selftestPassed,
  },
  // [rc4l] Firefox reconfigures its WebGPU context at every size the canvas takes, and refuses a zero one.
  {
    name: 'the canvas never goes to zero size, starting or switching fullscreen',
    init: COUNT_ZERO_CANVAS,
    evaluate: inPage(`${pause(3000)} Module.fuaCommand('fullscreen true'); ${pause(1000)} Module.fuaCommand('fullscreen false'); ${pause(1000)} return window.fuaZeroCanvas;`),
    until: EVAL,
    expect: (n) => (n ? `the canvas was sized to zero ${n} times` : ''),
  },
  // [rc4l] Each configure makes the browser new swap textures, which Chrome on Linux failed to give the page once the first frame configured it again.
  {
    name: 'the canvas is configured once through a level start',
    init: `window.fuaConfigures = 0; {
      const real = GPUCanvasContext.prototype.configure;
      GPUCanvasContext.prototype.configure = function (c) { window.fuaConfigures++; return real.call(this, c); };
    }`,
    evaluate: inPage(`${pause(3000)} return window.fuaConfigures;`),
    until: EVAL,
    expect: configuredOnce,
  },
  // [rc4l] A bullet's mark on the floor goes through the decal pass, which samples the scene's depth.
  {
    name: 'a mark on the floor draws without a device error',
    evaluate: inPage(`
      ${CONSOLE_AFTER}
      let seen = { boxes: 0, draws: 0 };
      // [rc4l] A few tries, since a software adapter can be slow enough that the level is not in play yet.
      for (let i = 0; i < 5 && !seen.draws; i++) {
        ${pause(1000)}
        Module.fuaCommand('+lookdown');
        ${pause(700)}
        Module.fuaCommand('-lookdown');
        Module.fuaCommand('+attack');
        ${pause(800)}
        Module.fuaCommand('-attack');
        ${pause(1000)}
        const pass = /deferred pass: (\\d+) boxes in (\\d+) draws/.exec(await consoleAfter('fua_projdecals_stats'));
        if (pass) seen = { boxes: Number(pass[1]), draws: Number(pass[2]) };
      }
      return seen;`),
    until: EVAL,
    expect: marked,
  },
  // [rc4l] Firefox's WebGPU gave gl_FragCoord.w as w rather than 1/w, so every fragment read the light grid's nearest depth slice and a distant light lit nothing (queue #68).
  {
    name: 'a distant light draws the same through the light grid as without it, at full and at half scale',
    firefox: true,
    query: `file=${POINTLIGHT_WAD}&map=MAP01`,
    init: serveData(POINTLIGHT_WAD, buildPointlightWad()),
    evaluate: inPage(`${GRAB_FRAME}
      const frame = async (command) => { Module.fuaCommand(command); ${pause(300)} return grabFrame(); };
      ${pause(3000)}
      // [rc4l] At full scale throughout, so a slow adapter's dynamic resolution cannot change the scale between frames compared.
      Module.fuaCommand('fua_dg_dynres_force 1');
      const at = [];
      for (const v of ${JSON.stringify(LIGHT_VANTAGES.map(({ name, at: { x, y } }) => ({ name, x, y })))}) {
        Module.fuaCommand('warp ' + v.x + ' ' + v.y);
        ${pause(1000)}
        const grid = await frame('fua_dg_clusters 1'), none = await frame('fua_dg_clusters 0'), dark = await frame('fua_dg_dynlights 0');
        Module.fuaCommand('fua_dg_dynlights 1');
        // [rc4l] The same at half scale (features/dynres), whose tiles are cut from the scene's pixels rather than the frame's.
        Module.fuaCommand('fua_dg_dynres_force 0.5');
        const halfNone = await frame('fua_dg_clusters 0'), halfGrid = await frame('fua_dg_clusters 1');
        Module.fuaCommand('fua_dg_dynres_force 1');
        at.push({ name: v.name, grid, none, dark, halfGrid, halfNone });
      }
      Module.fuaCommand('fua_dg_dynres_force 0');
      return at;`),
    until: EVAL,
    expect: gridMatches,
  },
  // [rc4l] A browser carries every write through its GPU process, so rooms whose light changes every tic reach it as sector light table entries, never as their surfaces sent again.
  {
    name: 'light changing every tic reaches the page as sector light table entries, not surfaces sent again',
    firefox: true,
    query: `file=${LIGHTTABLE_WAD}&map=MAP02`,
    init: `${WATCH_GPU_CALLS}\n${serveData(LIGHTTABLE_WAD, buildLightTableWad())}`,
    evaluate: inPage(`
      ${pause(3000)}
      Module.fuaCommand('r_drawplayersprites 0');
      const glow = ${JSON.stringify(LIGHTTABLE_VANTAGES.find((v) => v.name === 'glow').at)};
      Module.fuaCommand('warp ' + glow.x + ' ' + glow.y);
      ${pause(1500)}
      window.fuaGpuCalls.from = performance.now();
      window.fuaGpuCalls.by = {};
      ${pause(3000)}
      const by = window.fuaGpuCalls.by, seconds = (performance.now() - window.fuaGpuCalls.from) / 1000;
      const calls = (k) => (by[k] ? by[k].calls : 0) / seconds;
      return { pieceCopies: calls('copy to fua scene piece data'), tableCopies: calls('copy to fua sector light') };`),
    until: EVAL,
    expect: lightTableSends,
  },
  // [rc4l] A browser's present reset the deadline its frames kept, so every frame was due and the limit held nothing there.
  {
    name: 'vid_maxfps holds the page to its frame rate',
    firefox: true,
    evaluate: inPage(`
      ${CONSOLE_AFTER}
      const apart = async () => {
        const m = /frame\\/present_ms\\s+ms\\s+[\\d.]+\\s+([\\d.]+)/.exec(await consoleAfter('fua_stats frame/present_ms'));
        return m ? Number(m[1]) : -1;
      };
      ${pause(3000)}
      Module.fuaCommand('vid_maxfps 35');
      // [rc4l] Long enough for the stat's window (kStatsFrames in telemetry.cpp) to hold only frames at this limit.
      ${pause(8000)}
      const held = await apart();
      Module.fuaCommand('vid_maxfps 0');
      ${pause(3000)}
      const free = await apart();
      Module.fuaCommand('vid_maxfps 500');
      return { held, free };`),
    until: EVAL,
    expect: frameLimited,
  },
  // [rc4l] A browser times no GPU, so its frames are what the scale follows, and an open console's once-a-tic frames or a page out of focus once stepped it to its lowest.
  {
    name: 'dynamic resolution steps down under GPU load and back after it, reading no frame with the console up or out of focus',
    firefox: true,
    evaluate: inPage(`
      ${CONSOLE_AFTER}
      const report = async () => {
        const said = await consoleAfter('fua_dynres_report', 200), m = /scale ([\\d.]+)/.exec(said);
        return { scale: m ? Number(m[1]) : -1, held: /held while/.test(said) };
      };
      // [rc4l] The default target, which a browser aims at 60 fps since it times no GPU, met at rest.
      ${pause(4000)}
      const idle = (await report()).scale;
      Module.fuaCommand('fua_dg_gpuload 60000');
      // [rc4l] The lowest of the load's readings, since a trial step up can read full scale at any one moment.
      let loaded = 1;
      for (let i = 0; i < 8; i++) { ${pause(800)} const { scale } = await report(); if (scale >= 0 && scale < loaded) loaded = scale; }
      Module.fuaCommand('fua_dg_gpuload 0');
      // [rc4l] Back within twenty seconds, since frames paced to a 60 Hz display show no room and each step up waits for its trial, doubled by one the load undid; a wait doubled under the load once held to many more.
      let after = -1;
      for (let i = 0; i < 20 && after !== 1; i++) { ${pause(800)} after = (await report()).scale; }
      Module.fuaCommand('toggleconsole');
      ${pause(1000)}
      const consoleHeld = (await report()).held;
      Module.fuaCommand('toggleconsole');
      ${pause(1000)}
      // [rc4l] What an alt-tab sends the page.
      window.dispatchEvent(new Event('blur'));
      ${pause(1000)}
      const blurHeld = (await report()).held;
      window.dispatchEvent(new Event('focus'));
      ${pause(500)}
      return { idle, loaded, after, consoleHeld, blurHeld };`),
    until: EVAL,
    expect: dynresFollows,
  },
  {
    name: 'the sound waits for a click and plays after one',
    init: `window.fuaAudio = []; window.fuaBuffers = 0; {
      const AC = window.AudioContext; window.AudioContext = class extends AC { constructor(...a) { super(...a); window.fuaAudio.push(this); } };
      const make = BaseAudioContext.prototype.createBufferSource; BaseAudioContext.prototype.createBufferSource = function (...a) { window.fuaBuffers++; return make.apply(this, a); };
    }`,
    // [rc4l] Tics inline: this page is given no animation frame after the click's own, and a tic on the game thread resumes the level's sound a tic later, in the next.
    evaluate: inPage(`
      Module.fuaCommand('fua_gamethread 0');
      const before = window.fuaAudio.map((c) => c.state);
      console.log('check: click');
      for (let i = 0; i < 50 && !window.fuaAudio.every((c) => c.state === 'running'); i++) ${pause(100)}
      const buffers = window.fuaBuffers;
      // [rc4l] Waits for the first sound rather than counting a fixed window, since the click can land in the level's first frames, each over a second on a software adapter.
      for (let i = 0; i < 60 && window.fuaBuffers === buffers; i++) ${pause(100)}
      return { before, after: window.fuaAudio.map((c) => c.state), played: window.fuaBuffers - buffers };`),
    until: EVAL,
    expect: soundStarts,
  },
  // [rc4l] A player's page is the game and its footer's links alone, the tools coming back only with ?dev=1.
  {
    name: 'the page shows the game and its footer links, its tools only with dev=1',
    evaluate: inPage(`
      const shown = (id) => document.getElementById(id).getClientRects().length > 0;
      const href = (id) => document.getElementById(id).href;
      return { tools: shown('page-tools'), discord: shown('discord'), link: href('discord'), source: shown('source'), sourceLink: href('source'), license: shown('license'), licenseLink: href('license') };`),
    until: EVAL,
    expect: pageTrimmed,
  },
  // [rc4l] The loading screen's logo is staged beside the page and its name reads as one word once it closes up.
  {
    name: 'the loading screen has its logo and name',
    evaluate: inPage(`
      const logo = document.querySelector('#splash img');
      for (let i = 0; i < 50 && !logo.complete; i++) ${pause(100)}
      return { loaded: logo.naturalWidth > 0, name: document.getElementById('wordmark').textContent, said: document.getElementById('status-text').textContent };`),
    until: EVAL,
    expect: splashReady,
  },
  // [rc4l] A change of worker count as the level starts once joined workers still starting, which only the main thread it blocked could start, and the page never answered again.
  {
    name: 'the game thread turned off as a level starts leaves the page answering',
    evaluate: inPage(`
      Module.fuaCommand('fua_gamethread 0');
      ${pause(1000)}
      return 'answering';`),
    until: EVAL,
  },
  // [rc4l] The canvas follows the page's layout, and the frame follows the canvas rather than being cut to it.
  {
    name: 'the frame follows the page when it is resized',
    evaluate: inPage(`
      Module.fuaCommand('crosshair 1');
      Module.fuaCommand('crosshaircolor "00 ff 00"');
      console.log('check: resize 900x700');
      ${pause(1500)}
      Module.fuaCommand('screenshot');`),
    until: DOWNLOADED,
    download: true,
    expectShot: crosshairCentred,
  },
  // [rc4l] Each size makes the screen's targets again, and a browser frees the old ones only when its garbage collector runs; Firefox ran out of GPU memory part way through a window being dragged bigger.
  {
    name: 'resizing the page many times holds no more of the GPU than once',
    init: WATCH_TEXTURES,
    evaluate: inPage(`
      ${pause(2000)}
      const before = window.fuaHeld.size;
      for (let i = 0; i < 20; i++) { console.log('check: resize ' + (900 + i * 23) + 'x' + (600 + i * 17)); ${pause(250)} }
      ${pause(1500)}
      return { before, after: window.fuaHeld.size };`),
    until: EVAL,
    expect: heldOnce,
  },
  // [rc4l] Each level load uploads the level and its textures again, and a browser frees a released buffer only when its garbage collector runs; Firefox ran out of GPU memory on a map loaded the third time.
  // [rc4l] Judged after three levels, since the page's heap settles over the first few (the sprite atlas keeps its pages from one to the next) and flat after; twelve reloads showed no growth past them.
  {
    name: 'reloading the level holds no more memory',
    evaluate: soakInPage('reload', 9, 2500, 'MAP01', 3),
    until: EVAL,
    expect: soakHeld,
  },
  // [rc4l] Released buffers and textures are destroyed after the next frame rather than left to the garbage collector; a browser numbers buffers and textures apart, and a buffer sharing a kept texture's number went unkept (queue #48).
  {
    name: 'what a level change lets go of is destroyed, not left to the collector',
    evaluate: inPage(`
      ${pause(2000)}
      Module.fuaCommand('map MAP01');
      ${pause(3000)}
      ${HEAR_CONSOLE}
      Module.fuaCommand('fua_stats json gpu/');
      unhear();
      return lastJson('[', []);`),
    until: EVAL,
    expect: destroyedAsReleased,
  },
  // [rc4l] A wipe draws the console and menu once a step; they piled up under one 2D generation and were drawn past the 2D's vertices, which WebGPU refused for the whole frame.
  {
    name: 'a map change wipes to the new map without a device error',
    evaluate: inPage(`${pause(2000)} Module.fuaCommand('map MAP02'); ${pause(4000)} Module.fuaCommand('screenshot');`),
    until: DOWNLOADED,
    download: true,
    expectShot: blankGame,
  },
  // [rc4l] A page has no restart of its own, so wad_reload reloads it, which started on the page's own arguments and quietly kept the old WAD set.
  {
    name: 'wad_reload reloads the page onto the new set and map',
    evaluate: inPage(`${pause(2000)} Module.fuaCommand('wad_reload /freedoom2.wad map=MAP02'); return 'reloading';`),
    until: '^\\[log\\] map02 - ',
  },
  // [rc4l] A page that names a commercial game it does not carry started Freedoom without a word, even for a player who had added the file.
  {
    name: 'a page that needs the file does not start without it',
    query: '?iwad=doom2.wad&freedoom=0',
    evaluate: `(async () => { ${POPUP} await until(() => !box.hidden); return { title: of('h1'), button: of('.play'), off: box.querySelector('.play').disabled }; })()`,
    until: EVAL,
    expect: fileNeeded,
  },
  {
    name: 'a game the page lacks plays Freedoom when the player asks for it',
    query: '?iwad=doom2.wad&map=MAP01',
    evaluate: `(async () => { ${POPUP} await until(() => !box.hidden); press('Play with Freedoom!'); return started(); })()`,
    until: EVAL,
    expect: freedoomPlayed,
  },
  {
    name: 'a game the page lacks starts on the right version of its file and on no other',
    query: '?iwad=doom2.wad&map=MAP01',
    init: FREEDOOM_COUNTS,
    evaluate: `(async () => {
      ${POPUP}
      await until(() => !box.hidden);
      const title = of('h1'), first = of('.play');
      give('IWAD of another version', 'doom2.wad');
      await until(() => of('.notice'));
      const refused = of('.notice'), still = of('.play');
      give(await (await fetch('data/freedoom2.wad')).arrayBuffer(), 'DOOM2.WAD');
      await until(() => box.querySelector('.play.ready'));
      const ready = of('.play');
      press('Play Now!');
      return { title, first, refused, still, ready, ...await started() };
    })()`,
    until: EVAL,
    expect: iwadTaken,
  },
  {
    name: 'the next visit starts on the file added before, with no pop-up',
    query: '?iwad=doom2.wad&map=MAP01',
    init: FREEDOOM_COUNTS,
    evaluate: `(async () => { ${POPUP} return started(); })()`,
    until: EVAL,
    expect: iwadKept,
  },
  {
    name: 'a page\'s files can be taken while they arrive, and the game waits',
    query: '?',
    init: `${FREEDOOM_COUNTS} ${HOLD_FILE} ${WATCH_SAVES} ${madeFor({ name: 'Test Link', connect: '127.0.0.1:10666', iwad: 'doom2.wad', freedoom: true, files: [{ name: 'link.wad', url: 'data:application/octet-stream;base64,UFdBRAAAAAAMAAAA', size: 12 }] })}`,
    evaluate: `(async () => {
      ${POPUP}
      const wads = document.getElementById('cache'), all = wads.querySelector('.use'), names = () => window.fuaSaved.map((f) => f.name);
      document.getElementById('cache-link').click();
      await until(() => !wads.hidden && wads.querySelectorAll('.wad').length === 2);
      const link = wads.querySelectorAll('.wad')[1];
      link.click();
      await until(() => link.querySelector('.mark.asked'));
      const asked = !!link.querySelector('.mark.asked') && !names().length;
      window.fuaLetGo();
      await until(() => names().length);
      ${pause(3000)}
      const rows = [...wads.querySelectorAll('.wad strong')].map((e) => e.textContent), early = names(), begun = !!Module.fuaCommand;
      all.click();
      await until(() => names().length === 2 && wads.querySelectorAll('.mark.saved').length === 2);
      const off = all.disabled;
      wads.querySelector('.close').click();
      await until(() => Module.fuaCommand);
      return { rows, asked, early, begun, saved: window.fuaSaved, off, started: !!Module.fuaCommand };
    })()`,
    until: EVAL,
    expect: wadsRetrieved,
  },
  // [rc4l] Nothing answers at its address, and the registry asked to pass the join on lists no such server.
  {
    name: 'a page made for an experience loads its files and says why its server could not be joined',
    query: '?',
    init: madeFor({ name: 'Test Link', connect: '127.0.0.1:10666', iwad: 'freedoom2.wad', freedoom: true, files: [{ name: 'link.wad', url: 'data:application/octet-stream;base64,UFdBRAAAAAAMAAAA', size: 12 }] }),
    evaluate: `(async () => {
      const text = () => document.getElementById('console').textContent;
      for (let i = 0; i < 400 && !/Test Link: \\S/.test(text()); i++) ${pause(100)}
      return { title: document.title, shown: document.getElementById('experience-name').textContent, loaded: /adding .*link\\.wad/.test(text()), said: (/Test Link: (.*)/.exec(text()) || [])[1] };
    })()`,
    until: EVAL,
    expect: linkFailed,
  },
  // [rc4l] Chrome's private file system gives a real folder handle, so only the picker's own window is stood in for.
  {
    name: 'a folder given to the page feeds the engine\'s downloads and keeps them',
    query: '?iwad=tnt.wad&map=MAP01',
    init: `window.showDirectoryPicker = async () => (await navigator.storage.getDirectory()).getDirectoryHandle('My Games', { create: true });`,
    evaluate: `(async () => {
      ${POPUP}
      const dir = await showDirectoryPicker();
      const out = await (await dir.getFileHandle('mymod.wad', { create: true })).createWritable();
      await out.write(new TextEncoder().encode('PWAD\\0\\0\\0\\0\\x0c\\0\\0\\0'));
      await out.close();
      await until(() => !box.hidden);
      press('Use a folder');
      await until(() => box.querySelector('.zone.folder'));
      press('Play with Freedoom!');
      await started();
      ${CONSOLE_AFTER}
      const said = await consoleAfter('fua_download mymod.wad', 3000);
      Module.FS.writeFile('/fetched.pk3', 'PK');
      await Module.fuaFolder.save('/fetched.pk3');
      const files = [];
      for await (const f of dir.values()) files.push(f.name);
      return { said, files };
    })()`,
    until: EVAL,
    expect: folderUsed,
  },
  {
    name: 'a WAD on the page\'s own site is downloaded from it',
    evaluate: inPage(`
      ${CONSOLE_AFTER}
      const real = window.fetch, asked = [];
      window.fetch = async (url, options) => {
        if (!String(url).includes('/wads/')) return real(url, options);
        asked.push(String(url));
        return new Response(new TextEncoder().encode('PWAD\\0\\0\\0\\0\\x0c\\0\\0\\0'));
      };
      Module.fuaCommand('cl_fua_downloadsites ' + location.origin + '/wads/');
      const said = await consoleAfter('fua_download sitemod.wad', 3000);
      const file = FuaHome.find(Module.FS, 'sitemod.wad');
      return { said, asked, size: file ? Module.FS.stat(file).size : 0 };`),
    until: EVAL,
    expect: siteUsed,
  },
  // [rc4l] A browser's OpenAL reports a finished sound's whole length, often a sample short, so the channel took it for cut off and played it again: Doom 2's rocket blast after every BFG ball, its doors, the shotgun's cock; Freedoom's brain cube is one such sound.
  {
    name: 'a sound plays once',
    autoplay: true,
    init: WATCH_SOUNDS,
    evaluate: inPage(`
      ${pause(1500)}
      const from = window.fuaSounds.length;
      Module.fuaCommand('playsound brain/cube');
      ${pause(3500)}
      const sounds = window.fuaSounds.slice(from).filter((s) => s.len > 1);
      return sounds.length ? sounds.filter((s) => s.id === sounds[0].id).length : 0;`),
    until: EVAL,
    expect: playedOnce,
  },
  // [rc4l] The browser build has no libsndfile or mpg123, so before features/sound-decoders every sound not in Doom's own format was silent, the engine's own secret, connect and taunt sounds among them.
  {
    name: 'FLAC, Ogg Vorbis and WAV sounds play',
    autoplay: true,
    init: WATCH_SOUNDS,
    evaluate: inPage(`
      ${pause(1500)}
      const started = {};
      for (const [format, command] of [['FLAC', 'playsound misc/secret'], ['Ogg Vorbis', 'playsound zandronum/connect'], ['WAV', 'taunt']]) {
        const from = window.fuaSounds.length;
        Module.fuaCommand(command);
        ${pause(1500)}
        started[format] = window.fuaSounds.slice(from).filter((s) => s.len >= ${PIECE_S}).length;
      }
      return started;`),
    until: EVAL,
    expect: everyFormatPlayed,
  },
  // [rc4l] fua_gamethread: the tics run on a worker beside the page's frames, and the sounds a tic starts, here the pistol's, still play, started by the handoff on the page thread.
  {
    name: 'the game thread runs the tics and their sounds play',
    autoplay: true,
    init: WATCH_SOUNDS,
    evaluate: inPage(`
      ${HEAR_CONSOLE}
      Module.fuaCommand('fua_gamethread 1');
      ${pause(1500)}
      const from = window.fuaSounds.length;
      Module.fuaCommand('+attack');
      ${pause(1200)}
      Module.fuaCommand('-attack');
      ${pause(400)}
      Module.fuaCommand('fua_gamethread_report');
      ${pause(300)}
      unhear();
      const line = said.slice().reverse().find((l) => l.includes('game thread:')) || '';
      const m = /game thread: (\\d+) tics/.exec(line);
      return { tics: m ? Number(m[1]) : 0, sounds: window.fuaSounds.slice(from).length };`),
    until: EVAL,
    expect: threadedWithSound,
  },
  // [rc4l] SDL scales mouse motion by its window over the canvas, axis by axis, and learned the canvas's size only from the window's resize event, so fullscreen left the axes scaled apart; its window must match the canvas there and after.
  {
    name: 'the mouse is scaled alike on both axes through fullscreen',
    query: 'map=MAP01&dev=1',
    focused: true,
    evaluate: inPage(`
      ${HEAR_CONSOLE}
      const cvar = async (name) => { const m = /is "([^"]*)"/.exec((await ask(name, 200)).join(' ')); return m ? Number(m[1]) : NaN; };
      const apart = async () => {
        const r = document.getElementById('canvas').getBoundingClientRect();
        return Math.max(Math.abs((await cvar('vid_defwidth')) - r.width), Math.abs((await cvar('vid_defheight')) - r.height));
      };
      // [rc4l] Each read until it settles, since on a software adapter one frame can outlast any fixed wait and the canvas's new size reaches SDL a frame later.
      const settled = async () => {
        let d = await apart();
        for (const end = Date.now() + 10000; d > 1 && Date.now() < end; d = await apart()) { ${pause(250)} }
        return d;
      };
      ${pause(1500)}
      console.log('check: click fullscreen');
      for (const end = Date.now() + 10000; !document.fullscreenElement && Date.now() < end;) { ${pause(100)} }
      const entered = !!document.fullscreenElement;
      const full = await settled();
      await document.exitFullscreen().catch(() => {});
      const back = await settled();
      unhear();
      return { entered, full, back };`),
    until: EVAL,
    expect: ({ entered, full, back }) => (!entered ? 'the page never went fullscreen'
      : full <= 1 && back <= 1 ? '' : `SDL's window was ${full.toFixed(1)} px off the canvas in fullscreen and ${back.toFixed(1)} after`),
  },
  // [rc4l] A sound a tic on the game thread started kept no rolloff for its later start, so everything heard from a distance came out silent while every start still counted; shooters across the room must be heard.
  {
    name: 'sounds the game thread starts are heard at a distance',
    autoplay: true,
    init: WATCH_LEVEL,
    evaluate: inPage(`
      Module.fuaCommand('fua_gamethread 1');
      Module.fuaCommand('god');
      Module.fuaCommand('snd_musicvolume 0');
      ${pause(1000)}
      // [rc4l] A sound with no distance first, then quiet again before the shooters come.
      window.fuaLevel.reset();
      Module.fuaCommand('playsound brain/cube');
      for (const end = Date.now() + 10000; Date.now() < end && window.fuaLevel.peak() <= 0.05;) { ${pause(250)} }
      const control = Number(window.fuaLevel.peak().toFixed(4));
      ${pause(3000)}
      for (const m of ['ShotgunGuy', 'ShotgunGuy', 'ChaingunGuy']) Module.fuaCommand('summon ' + m + ' 256 0');
      ${pause(1500)}
      window.fuaLevel.reset();
      // [rc4l] Listened to until a shot is heard or twenty seconds pass, since a software adapter runs the shooters' tics a frame of a second or more apart.
      for (const end = Date.now() + 20000; Date.now() < end && window.fuaLevel.peak() <= control * ${HEARD_SHARE};) { ${pause(250)} }
      return { control, peak: Number(window.fuaLevel.peak().toFixed(4)), contexts: window.fuaLevel.contexts() };`),
    until: EVAL,
    expect: (heard) => heardAtDistance(heard),
  },
  // [rc4l] Tab is the automap's, so the page keeps the browser from moving the focus off the game with it.
  {
    name: 'game keys stay in the game',
    evaluate: inPage(`
      document.getElementById('canvas').focus();
      console.log('check: press Tab');
      ${pause(500)}
      return document.activeElement ? document.activeElement.id || document.activeElement.tagName : null;`),
    until: EVAL,
    expect: (focused) => (focused === 'canvas' ? '' : `Tab moved the focus to ${focused}`),
  },
  // [rc4l] Damage tint showed 0 and could not be changed, and instant replay could be turned on, in a build without GL or FFmpeg.
  {
    name: 'damage tint can be changed, and instant replay and the update check are off and greyed out',
    evaluate: inPage(`
      ${CONSOLE_AFTER}
      const read = async (name) => {
        const m = new RegExp('"' + name + '" is "([^"]*)"').exec(await consoleAfter(name));
        return m ? m[1] : null;
      };
      Module.fuaCommand('cl_damagetint 40');
      const tint = await read('cl_damagetint');
      Module.fuaCommand('cl_damagetint 100');
      return { tint, replay: await read('cl_fua_replay'), replayAvailable: await read('cl_fua_replay_available'), updates: await read('cl_fua_update_choosable') };`),
    until: EVAL,
    expect: browserOptions,
  },
  // [rc4l] Game keys did nothing until a frame off the game thread's schedule built SDL's key table, which fullscreen happened to cause; holding up must move the player.
  {
    name: 'a game key moves the player',
    evaluate: inPage(`
      ${HEAR_CONSOLE}
      const at = async () => {
        const m = /\\((-?[\\d.]+),(-?[\\d.]+)/.exec((await ask('currentpos')).find((l) => l.includes('position')) || '');
        return m ? [Number(m[1]), Number(m[2])] : null;
      };
      document.getElementById('canvas').focus();
      ${pause(5000)}
      const a = await at();
      // [rc4l] Held until the player moves or twenty seconds pass: a fixed hold came and went inside one frame of a software adapter, so the game saw a single tic of it.
      console.log('check: down ArrowUp');
      let moved = 0;
      for (const end = Date.now() + 20000; a && moved <= 32 && Date.now() < end;) {
        ${pause(500)}
        const b = await at();
        if (b) moved = Math.hypot(b[0] - a[0], b[1] - a[1]);
      }
      console.log('check: up ArrowUp');
      unhear();
      return a ? Math.round(moved) : -1;`),
    until: EVAL,
    expect: (moved) => (moved > 32 ? '' : `holding up moved the player ${moved} units`),
  },
  // [rc4l] A save's picture reads back a frame or two after the save is written, and goes into it then; a software adapter can take several seconds, so the check waits for it.
  // [rc4l] Saved by a bare name, as a player types it, which lands in the save directory the page keeps.
  {
    name: 'a save gets its picture',
    evaluate: inPage(`${pause(2000)} Module.fuaCommand('save checkpicture');
      let image = null;
      for (let i = 0; i < 40 && !(image && image.width > 1); i++) {
        ${pause(250)}
        const file = FuaHome.find(Module.FS, 'checkpicture.zds');
        if (file) image = await createImageBitmap(new Blob([Module.FS.readFile(file)], { type: 'image/png' })).catch(() => null);
      }
      if (!image) return { found: false };
      const draw = new OffscreenCanvas(image.width, image.height).getContext('2d');
      draw.drawImage(image, 0, 0);
      const px = draw.getImageData(0, 0, image.width, image.height).data;
      let lo = 255, hi = 0;
      for (let i = 0; i < px.length; i += 4) { const v = (px[i] + px[i + 1] + px[i + 2]) / 3; lo = Math.min(lo, v); hi = Math.max(hi, v); }
      window.dispatchEvent(new Event('pagehide'));
      await Module.fuaSaving;
      return { found: true, width: image.width, height: image.height, range: Math.round(hi - lo) };`),
    until: EVAL,
    expect: savePicture,
  },
  // [rc4l] The save the check above stored, there after a reload and loading without complaint.
  {
    name: 'a save survives a reload and loads',
    evaluate: inPage(`
      if (!FuaHome.find(Module.FS, 'checkpicture.zds')) return { found: false };
      const log = document.getElementById('console');
      const before = log.textContent.length;
      Module.fuaCommand('load checkpicture');
      ${pause(1500)}
      return { found: true, said: log.textContent.slice(before) };`),
    until: EVAL,
    expect: saveLoads,
  },
  {
    name: 'quitting stops the loop and offers to play again',
    evaluate: inPage(`
      ${COUNT_FRAMES}
      Module.fuaCommand('screenblocks 11');
      Module.fuaCommand('quit');
      frames = 0;
      const again = document.getElementById('again');
      for (let i = 0; i < 50 && again.hidden; i++) ${pause(100)}
      ${pause(500)}
      return { again: !again.hidden, frames };`),
    until: EVAL,
    expect: (v) => (!v.again ? 'the page did not offer to play again' : v.frames ? `${v.frames} frames ran after quitting` : ''),
  },
  { name: 'a reload keeps what was set before quitting', evaluate: inPage(`Module.fuaCommand('screenblocks');`), until: '"screenblocks" is "11"' },
  {
    name: 'leaving the page stores the config without a word in the console',
    evaluate: inPage(`
      const log = document.getElementById('console'), before = log.textContent.length;
      Module.fuaCommand('screenblocks 9');
      window.dispatchEvent(new Event('pagehide'));
      const stored = await Module.fuaSaving;
      ${pause(300)}
      return { stored, said: log.textContent.slice(before) };`),
    until: EVAL,
    expect: storedQuietly,
  },
  { name: 'a reload keeps what was set before leaving', evaluate: inPage(`Module.fuaCommand('screenblocks');`), until: '"screenblocks" is "9"' },
  // [rc4l] A page closed in one go never says it is leaving, and lost every setting changed since it loaded.
  {
    name: 'a setting is stored within seconds, with no word of leaving',
    evaluate: inPage(`
      Module.fuaCommand('screenblocks 8');
      const kept = async () => { const s = FuaIni.shelf(), [used] = (await s.list()).filter((r) => r.name === 'forkundera.ini'); return used && await s.text(used.id); };
      for (let i = 0; i < 100 && !/^screenblocks=8$/m.test(await kept()); i++) ${pause(100)}
      return /^screenblocks=8$/m.test(await kept());`),
    until: EVAL,
    expect: (kept) => (kept ? '' : 'ten seconds on it was not in the stored settings'),
  },
  // [rc4l] The game takes every key pressed on the page, so without a guard a name typed in the pop-up went to the player's binds and never to its box.
  {
    name: 'keys pressed in the settings pop-up stay out of the game',
    evaluate: inPage(`
      ${HEAR_CONSOLE}
      const pressed = async () => { const from = said.length; console.log('check: press ArrowUp'); ${pause(1000)} return said.slice(from).some((l) => l.includes('heard in the game')); };
      Module.fuaCommand('bind uparrow "echo heard in the game"');
      ${pause(500)}
      document.getElementById('ini-link').click();
      ${pause(1000)}
      const open = await pressed();
      document.querySelector('#ini .close').click();
      const closed = await pressed();
      Module.fuaCommand('bind uparrow +forward');
      unhear();
      return { open, closed };`),
    until: EVAL,
    expect: ({ open, closed }) => (open ? 'the game heard a key pressed in the pop-up' : closed ? '' : 'the game heard no key once it was closed'),
  },
  {
    name: 'a UZDoom ini chosen in the game starts it again',
    init: `addEventListener('load', () => { if (performance.getEntriesByType('navigation')[0].type === 'reload') console.log('the page started again'); });`,
    evaluate: inPage(`
      ${pause(1000)}
      document.getElementById('ini-link').click();
      ${pause(500)}
      const held = new DataTransfer(), input = document.querySelector('#ini input[type=file]');
      held.items.add(new File(['# This file was generated by UZDoom 5.0.1\\n[GlobalSettings]\\nm_sensitivity_x=3\\n[Doom.Player]\\nname=Checker\\n[Doom.Bindings]\\nw=+forward\\nf12=screenshot\\n'], 'player.ini'));
      input.files = held.files;
      input.dispatchEvent(new Event('change'));
      ${pause(500)}
      document.querySelector('#ini .use').click();`),
    until: '^\\[log\\] the page started again',
  },
  {
    name: 'the next visit is on that ini too, and the one before it is still there',
    evaluate: inPage(`
      ${HEAR_CONSOLE}
      const name = (await ask('name')).join(' '), binds = (await ask('bind')).join(' ');
      unhear();
      const files = (await FuaIni.shelf().list()).sort((a, b) => b.when - a.when).map((r) => r.name);
      return { name, key: /f12 .?screenshot/i.test(binds), files };`),
    until: EVAL,
    expect: ({ name, key, files }) => (!name.includes('Checker') ? `the name was ${name}` : !key ? 'its key was not bound'
      : files.join() === 'player.ini,forkundera.ini' ? '' : `the files kept were ${files.join(', ')}`),
  },
  {
    name: 'a recoverable error goes to the console and the loop goes on',
    evaluate: inPage(`${COUNT_FRAMES} Module.fuaCommand('error checking'); frames = 0; ${pause(1000)} return { frames, shown: !document.getElementById('error').hidden };`),
    until: EVAL,
    expect: (v) => (v.shown ?'the page showed it as fatal' : !v.frames ? 'no frames ran after it' : ''),
  },
  {
    name: 'a fatal error stops the loop and shows on the page',
    evaluate: inPage(`${COUNT_FRAMES} Module.fuaCommand('error_fatal checking'); frames = 0; ${pause(1000)} const e = document.getElementById('error'); return { frames, shown: e.hidden ? '' : e.textContent };`),
    until: EVAL,
    expect: (v) => (!v.shown.includes('checking') ? 'the page did not show it' : v.frames ? `${v.frames} frames ran after it` : ''),
  },
  {
    name: 'a crash in a frame stops the game and offers its report',
    evaluate: inPage(`
      ${COUNT_FRAMES}
      ${pause(1500)}
      ${CRASH_IN_FRAME}
      ${READ_REPORT}
      frames = 0;
      ${pause(500)}
      return { frames, shown: document.getElementById('error-text').textContent, offered: !document.getElementById('report').hidden, status: status.textContent,
        stack: !!last && last.event.exception.values[0].stacktrace.frames.some((f) => f.filename.endsWith('forkundera.wasm')) };`),
    until: EVAL,
    expect: crashOffered,
  },
  // [rc4l] Out of graphics memory, what was being made is unusable and every frame is refused, which left the last frame on the canvas with no panel; the device reports one as the page's own error does.
  {
    name: 'a game that can no longer draw stops and offers its report',
    deviceError: true,
    evaluate: inPage(`
      ${COUNT_FRAMES}
      ${pause(1500)}
      Module.preinitializedWebGPUDevice.dispatchEvent(new GPUUncapturedErrorEvent('uncapturederror', { error: new GPUOutOfMemoryError('checking out of memory') }));
      ${READ_REPORT}
      frames = 0;
      ${pause(500)}
      return { frames, shown: document.getElementById('error-text').textContent, offered: !document.getElementById('report').hidden };`),
    until: EVAL,
    expect: stoppedOffered,
  },
  // [rc4l] The checks' build may not send, so this one hands the page a DSN, and keeps what would leave the page.
  {
    name: 'a crash report reaches the tracker with the game it happened in',
    init: `window.fuaSent = []; {
      const real = window.fetch;
      window.fetch = (url, init) => String(url).includes('/envelope/') ? (window.fuaSent.push({ url: String(url), body: init.body }), Promise.resolve(new Response('{}'))) : real(url, init);
    }`,
    evaluate: inPage(`
      ${pause(1500)}
      const reporter = Module.fuaCrashReporter;
      const told = reporter.context();
      Module.fuaCommand('cl_crashreports 0');
      const off = reporter.context().reporting;
      Module.fuaCommand('cl_crashreports 1');
      const on = reporter.context().reporting;
      reporter.setContext({ ...reporter.context(), dsn: 'https://checking@127.0.0.1/1' });
      ${CRASH_IN_FRAME}
      ${READ_REPORT}
      const sent = window.fuaSent[0];
      const event = sent ? JSON.parse(sent.body.split('\\n')[2]) : null;
      return { release: told.release || '', map: told.map || '', files: told.files || [], off, on, url: sent ? sent.url : '',
        event: event && { level: event.level, files: event.extra.load_order }, status: status.textContent };`),
    until: EVAL,
    expect: reportSent,
  },
];

// [rc4l] Whether a check passed: its line matched, an evaluation returned what the check wants, a screenshot (img, decoded) shows what it should, and its lines hold no device error unless it makes one (deviceError); an expect answering { skip } is a check this browser cannot judge, with the reason.
export function judge(check, matched, img = null, lines = []) {
  if (!matched) return { ok: false, reason: `no line matched /${check.until}/${lines.includes(HUNG) ? ', and the page stopped answering: smoke.mjs --stacks true names where' : ''}` };
  if (matched.startsWith('[eval] threw')) return { ok: false, reason: matched.slice('[eval] '.length) };
  const reason = (check.deviceError ? '' : gpuError(lines))
    || (check.expect && check.expect(JSON.parse(matched.replace(/^\[eval\] /, ''))))
    || (check.expectShot && (img ? check.expectShot(img) : 'no screenshot'));
  if (reason && reason.skip) return { ok: true, skip: reason.skip };
  return reason ? { ok: false, reason } : { ok: true };
}

// [rc4l] Shooters across the room heard, judged only where a sound with no distance (control) was heard at all: a runner whose browser makes no sound cannot tell a silent distance from silence.
export function heardAtDistance({ control, peak, contexts }) {
  if (!(control > 0.05)) return { skip: `the page made no sound at all, a sound with no distance peaking at ${control} RMS (audio ${JSON.stringify(contexts)})` };
  return peak > control * HEARD_SHARE ? '' : `shooters across the room came out at ${peak} RMS at most, while a sound with no distance peaked at ${control}`;
}

// [rc4l] The checks whose names contain `only`, or all of them; a later check may need the state an earlier one left.
export function selectChecks(checks, only) {
  if (!only) return checks;
  // [rc4l] Several texts split at |, each check that holds any of them run in the suite's order, so a sequence on one profile (a check before a soak) runs without the rest.
  const texts = only.split('|').map((s) => s.trim()).filter(Boolean);
  return checks.filter((c) => texts.some((s) => c.name.includes(s)));
}

// [rc4l] The page a check opens: the run's own, or the run's with the check's query in place of its own.
export function checkUrl(url, c) {
  if (!c.query) return url;
  const u = new URL(url);
  u.search = c.query;
  return u.href;
}

// [rc4l] Why a check does not run in this browser, or '': the Firefox driver has no input, screenshot or carried profile, so only a check marked firefox runs there.
export function notIn(browser, c) {
  return browser === 'firefox' && !c.firefox ? 'it needs what only the Chrome driver does' : '';
}

export async function check({ url, checks = CHECKS, seconds = 60, software = false, throttle = 0, browser = 'chrome', onResult = console.log }) {
  const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'fua-check-'));
  const shots = fs.mkdtempSync(path.join(os.tmpdir(), 'fua-check-shots-'));
  const run = smokeIn(browser);
  let failed = 0, named = false;
  try {
    for (const [i, c] of checks.entries()) {
      const elsewhere = notIn(browser, c);
      if (elsewhere) { onResult(`SKIP ${c.name}: ${elsewhere}`); continue; }
      const shot = c.shot ? path.join(shots, `check-${i}.png`) : undefined;
      const downloadDir = c.download ? fs.mkdtempSync(path.join(shots, `check-${i}-`)) : undefined;
      const logFile = path.join(shots, `check-${i}-chrome.log`);
      const { matched, lines, version } = await run({ url: checkUrl(url, c), profile, seconds, software, throttle, autoplay: !!c.autoplay, focus: !!c.focused, shot, downloadDir, logFile, until: c.until, evaluate: c.evaluate, after: 1, init: c.init, onLine: () => {} });
      if (!named) { onResult(`browser: ${version}`); named = true; }
      const picture = shot || (downloadDir && fs.readdirSync(downloadDir).filter((f) => f.endsWith('.png')).map((f) => path.join(downloadDir, f))[0]);
      const { ok, reason, skip } = judge(c, matched, picture && fs.existsSync(picture) ? decodePNG(picture) : null, lines);
      onResult(`${skip ? 'SKIP' : ok ? 'PASS' : 'FAIL'} ${c.name}${skip ? ': ' + skip : ok ? '' : ': ' + reason}`);
      if (!ok) {
        failed++;
        for (const line of lines.slice(-20)) onResult(`  ${line.slice(0, 300)}`);
        if (fs.existsSync(logFile)) for (const line of gpuLogLines(fs.readFileSync(logFile, 'utf8'))) onResult(`  [chrome] ${line}`);
        if (shot || downloadDir) onResult(`  screenshot: ${shot || downloadDir}`);
      }
    }
  } finally {
    removeQuietly(profile);
    if (!failed) removeQuietly(shots);
  }
  return failed;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const only = args.includes('--only') ? args[args.indexOf('--only') + 1] : null;
  // [rc4l] --throttle N slows the page's own thread N times, as a slow machine's is.
  const throttle = args.includes('--throttle') ? Number(args[args.indexOf('--throttle') + 1]) : 0;
  // [rc4l] --browser firefox runs the checks marked firefox in Firefox (firefox.mjs), whose WebGPU differs from Chrome's.
  const browser = args.includes('--browser') ? args[args.indexOf('--browser') + 1] : 'chrome';
  const root = args.find((a, i) => !a.startsWith('--') && !['--only', '--throttle', '--browser'].includes(args[i - 1])) ?? 'dist-web';
  const checks = selectChecks(CHECKS, only);
  if (!checks.length) { console.error(`no check's name contains "${only}"`); process.exit(2); }
  const { server, origin } = await serveLocally(root);
  const failed = await check({
    url: `${origin}/?map=MAP01`,
    checks,
    software: args.includes('--software'),
    throttle,
    browser,
    seconds: args.includes('--software') || throttle > 1 ? 180 : 60,
  });
  server.close();
  process.exit(failed ? 1 : 0);
}
