// [rc4l] The online menu's text boxes and scroll bars (features/menu-widgets): exit 0 when its search box takes typing, selecting, word jumps, double clicks and mouse
// selections, a text longer than the box shows the part being edited, and the map, file and player lists follow a dragged bar and let go of it.
//
// usage:  node scenarios/browserwidgets.mjs
import path from "node:path";
import { runScenarioIfMain, compareNetplay, writeTemplateFile } from "../src/template.mjs";
import { launchNetplay } from "../src/netplay.mjs";
import { readMenu, typeText, chords, click, drag, clickLabel, mouseMoveEvent, wheel } from "../src/ui.mjs";
import { buildBrowserPicturesWad, near } from "./browserpictures.mjs";
import { pixelOf } from "./headerstyle.mjs";
import { openLanBrowser } from "./browsericons.mjs";
import { wad } from "../src/udmf.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

export const HOSTNAME = "FUA widgets";
export const THUMB = [255, 0, 255], TRACK = [0, 255, 0];
export const STYLE = "scrollbar { track 00FF00 1  thumb FF00FF 1  hosttrack 00FF00 1  hostthumb FF00FF 1 }\n";

// [rc4l] Enough files and bots that both of a server's lists need their bars.
export const FILES = Array.from({ length: 14 }, (_, i) => `zxw${String(i + 1).padStart(2, "0")}`);
export const BOTS = 14;

// [rc4l] What is typed or pressed on the search box in turn, and what it must then read; a mouse step says where along the text it lands, in shares of its width.
export const LONG = "abcdefghijklmnopqrstuvwxyz0123456789";
export const STEPS = [
  { do: { type: "one two" }, reads: "one two" },
  { do: { keys: ["ctrl+a"], type: "x" }, reads: "x" },
  { do: { type: " yz" }, reads: "x yz" },
  { do: { keys: ["home"], type: "a" }, reads: "ax yz" },
  { do: { keys: ["end", "ctrl+shift+left"], type: "q" }, reads: "ax q" },
  { do: { keys: ["ctrl+backspace"], type: "b" }, reads: "ax b" },
  { do: { keys: ["home", "del"] }, reads: "x b" },
  { do: { keys: ["ctrl+a"], type: "red green" }, reads: "red green" },
  { do: { double: 0.8, type: "Z" }, reads: "red Z" },
  { do: { keys: ["ctrl+a"], type: "abcdefgh" }, reads: "abcdefgh" },
  { do: { drag: [1.1, -0.1], type: "K" }, reads: "K" },
  { do: { type: "mno", keys: ["shift+left", "shift+left"], then: "P" }, reads: "KmP" },
  { do: { click: 0.01, type: "J" }, reads: "JKmP" },
  { do: { times: 3, double: 0.5, type: "all" }, reads: "all" },
  { do: { keys: ["ctrl+a", "backspace"], type: LONG }, ends: LONG.slice(-6) },
  { do: { keys: ["home"] }, starts: LONG.slice(0, 6) },
];

// [rc4l] What the search box reads: the text on the tabs' line to their right, and whether it is what the step asks.
export function searchText(texts) {
  const tab = texts.find((t) => t.text.trim() === "PUBLIC");
  return tab ? texts.find((t) => Math.abs(t.y - tab.y) <= 3 && t.x > tab.x + 400) ?? null : null;
}
export function stepFault(step, text) {
  const want = step.reads ?? step.ends ?? step.starts;
  const ok = step.reads !== undefined ? text === want : step.ends !== undefined ? text.endsWith(want) : text.startsWith(want);
  return ok ? null : `${JSON.stringify(step.do)} left "${text}", not ${step.reads !== undefined ? "" : step.ends !== undefined ? "one ending in " : "one starting with "}"${want}"`;
}

// [rc4l] Every bar in the frame as { x, top, bottom, thumbTop, thumbBottom }, down one column of each.
export function findBars(img) {
  const isThumb = near(THUMB, 40), isTrack = near(TRACK, 40);
  const bars = [];
  for (let x = 0; x < img.w; x++) for (let y = 0; y < img.h; y++) {
    const on = (yy) => yy < img.h && (isThumb(pixelOf(img, x, yy)) || isTrack(pixelOf(img, x, yy)));
    if (!on(y)) continue;
    const top = y;
    let thumbTop = -1, thumbBottom = -1;
    for (; on(y); y++) if (isThumb(pixelOf(img, x, y))) { if (thumbTop < 0) thumbTop = y; thumbBottom = y; }
    if (y - top < 20 || thumbTop < 0 || bars.some((b) => Math.abs(b.x - x) < 12 && b.top === top)) continue;
    bars.push({ x: x + 1, top, bottom: y - 1, thumbTop, thumbBottom });
  }
  return bars;
}

// [rc4l] Three frames of one bar: before, dragged to its end, and after the pointer left it.
export function barFaults(name, [before, dragged, after], lastShown) {
  if (!before || !dragged || !after) return [`the ${name} bar is not drawn`];
  const faults = [];
  if (before.thumbTop > before.top + 1) faults.push(`the ${name} bar does not start at the top`);
  if (dragged.thumbBottom < dragged.bottom - 2) faults.push(`the ${name} bar stopped ${dragged.bottom - dragged.thumbBottom} pixels short of its end`);
  if (!lastShown) faults.push(`the ${name} list does not show its last row at the end of its bar`);
  if (after.thumbTop !== dragged.thumbTop) faults.push(`the ${name} bar kept following the pointer once let go`);
  return faults;
}

export function judgeBrowserWidgetsFrom(label, faults) {
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `${STEPS.length} edits and the map, file and player bars do as they are told`}`, failed: faults.length ? 1 : 0 };
}

async function runStep(c, { do: act }) {
  const at = async (share) => { const t = searchText((await readMenu(c)).texts); return { x: Math.round(t.x + t.w * share), y: t.y + 4 }; };
  if (act.double !== undefined) { await cap.sleep(700); const p = await at(act.double); for (let i = 0; i < (act.times ?? 2); i++) await click(c, p.x, p.y); }
  if (act.drag) { const a = await at(act.drag[0]), b = await at(act.drag[1]); await drag(c, a.x, a.y, b.x, b.y); }
  // [rc4l] A wait first, so the click is not the second half of a double.
  if (act.click !== undefined) { await cap.sleep(700); const p = await at(act.click); await click(c, p.x, p.y); }
  if (act.keys && act.type && act.then) await typeText(c, act.type);
  if (act.keys) await chords(c, act.keys);
  if (act.then || act.type) await typeText(c, act.then ?? act.type);
  await cap.sleep(120);
}

export async function judgeNetplay(set, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");
  for (let i = 0; i < BOTS; i++) await cap.exec(set.server.c, "addbot");

  const { c } = await openLanBrowser(set, HOSTNAME, "PUBLIC");
  const dir = tempDir("browserwidgets-");
  const bars = async (name) => findBars(decodePNG(await captureVulkan(c, path.join(dir, `${name}.png`))));
  const shows = async (re) => (await readMenu(c)).texts.some((t) => re.test(t.text.trim()));
  const faults = [];

  // [rc4l] The bar at `index` from the top, pulled to its end and let go of with the pointer moving back up.
  const pull = async (name, index, last) => {
    const pick = (list) => [...list].sort((a, b) => a.top - b.top)[index];
    // [rc4l] The server's files and players reach the page a moment after its name.
    let before;
    for (let tries = 0; tries < 20 && !before; tries++) { before = pick(await bars(`${name}-0`)); if (!before) await cap.sleep(300); }
    if (!before) return barFaults(name, []);
    await drag(c, before.x, Math.round((before.thumbTop + before.thumbBottom) / 2), before.x + 30, before.bottom + 20);
    await cap.sleep(200);
    const dragged = pick(await bars(`${name}-1`)), lastShown = await shows(last);
    await c.rpc("input.event", mouseMoveEvent(before.x, before.top));
    await cap.sleep(200);
    return barFaults(name, [before, dragged, pick(await bars(`${name}-2`))], lastShown);
  };
  faults.push(...await pull("file", 0, new RegExp(`${FILES.at(-1)}`, "i")));
  faults.push(...await pull("player", 1, /./));

  await clickLabel(c, "Search");
  for (const step of STEPS) {
    await runStep(c, step);
    const fault = stepFault(step, searchText((await readMenu(c)).texts)?.text.trim() ?? "");
    if (fault) faults.push(fault);
  }

  await chords(c, ["ctrl+a", "backspace"]);
  for (const text of ["HOST", "NEW", "MAPS"]) { await clickLabel(c, text); await cap.sleep(500); }
  faults.push(...await pull("map", 0, /^MAP32$/));
  const box = (await readMenu(c)).texts.find((t) => t.text.trim() === "MAP32");
  await wheel(c, box?.x ?? 0, box?.y ?? 0, "up", 3);
  await cap.sleep(200);
  if (await shows(/^MAP32$/)) faults.push("the wheel left the map list at its end");
  return judgeBrowserWidgetsFrom(label, faults);
}

export const CONFIGS = [{ name: "lan", players: 0, broadcast: true, serverCvars: { sv_maxclients: 32, sv_maxplayers: 32 } }];

// [rc4l] The template's own launch with more files on the server, which a config cannot ask for.
const launch = (opts) => launchNetplay({ ...opts, files: [...opts.files, ...FILES.map((name) => writeTemplateFile(name, wad([{ name: name.toUpperCase(), data: name }])))] });

runScenarioIfMain(import.meta.url, () => ({ name: "browserwidgets", wad: buildBrowserPicturesWad(STYLE, {}), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), (opts) => compareNetplay(opts, { launch }));
