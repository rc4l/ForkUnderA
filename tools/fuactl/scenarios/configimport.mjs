// [Doruk-Aksoy] features/config-import on Freedoom 2, imported in the game and at a start with -fua_importconfig: exit 0 when a Zandronum and a UZDoom ini each bring their changed settings, keys, aliases and an unloaded mod's keys, leave out untouched old defaults and server settings, write a backup, and all of it is still there in a second launch.
//
// usage:  node scenarios/configimport.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { slashed } from "../src/launch.mjs";
import { withAttached } from "../src/session.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The old inis, without volumes so an import never unmutes a test engine: `want` holds settings after the import, `keys` the saved key sections.
export const CASES = [
  {
    name: "zandronum", file: "zandronum.ini",
    ini: {
      LastRun: { Version: 210, "Version-ZANDRONUM": 181 },
      GlobalSettings: { mouse_sensitivity: 2.5, snd_channels: 32, gl_seamless: "false", vid_renderer: 0, vid_maxfps: 144 },
      "Doom.ConsoleVariables": { crosshair: 3, gl_lightmode: 3, gl_fogmode: 0 },
      "Doom.LocalServerInfo": { sv_cheats: 1 },
      "Doom.ConsoleAliases": { Name: "importedalias", Command: "echo imported" },
      "Doom.Bindings": { j: "+jump", h: "importedalias" },
      "Doom.DNDKEYS.Bindings": { f: "+dnd_cast" },
    },
    want: { mouse_sensitivity: "2.5", vid_maxfps: "144", crosshair: "3", r_fogmode: "0", r_lightmode: "8", r_seamless: "true", snd_channels: "128" },
    carried: { mouse_sensitivity: "2.5", vid_maxfps: "500", crosshair: "3", r_fogmode: "2" },
  },
  {
    name: "uzdoom", file: "uzdoom_portable.ini",
    ini: {
      LastRun: { Version: 234 },
      GlobalSettings: { m_sensitivity_x: 5, m_sensitivity_y: 5, m_pitch: 1, vid_preferbackend: 0, gl_texture_filter: 6, gl_texture_filter_anisotropic: 4, cl_run: "false" },
      "Doom.ConsoleVariables": { gl_lightmode: 0, crosshair: 5 },
      "Doom.Bindings": { J: "+jump", Key_200: "+use" },
      "Doom.DNDKEYS.Bindings": { F: "+dnd_cast" },
    },
    // [Doruk-Aksoy] UZDoom turns less per mouse unit on Windows than elsewhere.
    want: { mouse_sensitivity: process.platform === "win32" ? "2.5" : "3.33333", vid_backend: "3", r_lightmode: "2", crosshair: "5", r_texture_filter: "0", r_texture_filter_anisotropic: "4", cl_run: "true" },
    carried: { mouse_sensitivity: process.platform === "win32" ? "2.5" : "3.33333", vid_backend: "1", r_lightmode: "8", crosshair: "5", cl_run: "false" },
  },
];

// [Doruk-Aksoy] Sections as ini text, and ini text as sections, names and keys in lower case and the last of a repeated key kept.
export function iniText(sections) {
  return Object.entries(sections).map(([name, entries]) => `[${name}]\n${Object.entries(entries).map(([k, v]) => `${k}=${v}\n`).join("")}`).join("\n");
}

export function readIni(text) {
  const out = {};
  let section = null;
  for (const line of String(text).split(/\r?\n/)) {
    const head = /^\[(.+)\]$/.exec(line);
    const entry = /^([^#=][^=]*)=(.*)$/.exec(line);
    if (head) section = out[head[1].toLowerCase()] ??= {};
    else if (entry && section) section[entry[1].toLowerCase()] = entry[2];
  }
  return out;
}

// [Doruk-Aksoy] What is wrong with the settings a launch holds, as text, none when every one is as wanted.
export function judgeSettings(label, want, got) {
  return Object.entries(want).filter(([name, value]) => got[name] !== value && Number(got[name]) !== Number(value))
    .map(([name, value]) => `${label}: ${name} is ${got[name]}, want ${value}`);
}

// [Doruk-Aksoy] What is wrong with the ini an import saved: the old keys, the unloaded mod's and no server setting.
export function judgeSaved(label, saved) {
  const faults = [];
  if (saved["doom.bindings"]?.j !== "+jump") faults.push(`${label}: j is saved as ${saved["doom.bindings"]?.j}, want +jump`);
  if (saved["doom.dndkeys.bindings"]?.f !== "+dnd_cast") faults.push(`${label}: the unloaded mod's key was not saved`);
  if (saved["doom.localserverinfo"]?.sv_cheats === "true") faults.push(`${label}: a server setting came over`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with the keys after an import at the start, as `bind KEY` prints each: the old ones, ours on a key they left free only when the command is our own.
export function judgeKeys(label, { j, comma, t }) {
  const faults = [];
  if (!/\+jump/.test(j)) faults.push(`${label}: j says "${j.trim()}", want +jump`);
  if (!/fua_clip/.test(comma)) faults.push(`${label}: our own command on a free key was lost: "${comma.trim()}"`);
  if (/messagemode/.test(t)) faults.push(`${label}: a key the old port left free came back: "${t.trim()}"`);
  return faults;
}

async function readSettings(c, want) {
  const got = {};
  for (const name of Object.keys(want)) got[name] = cap.echoedCvar(await cap.exec(c, name), name);
  return got;
}

const launch = (port, extra = {}) => ({ port, map: "MAP01", iwad: FREEDOOM2, cvars: MUTE, ...extra });

// [Doruk-Aksoy] One old ini imported into a fresh launch, then a second launch on the settings the first one saved.
async function runCase(c, port, dir) {
  const old = path.join(dir, c.file);
  const before = iniText(c.ini);
  fs.writeFileSync(old, before, "utf8");
  const logDir = path.join(dir, "first");
  fs.mkdirSync(logDir);
  let faults = [];
  await withAttached(launch(port, { logDir }), async (cl) => {
    await cap.waitInLevel(cl, cl.scaled(60000));
    const said = await cap.exec(cl, `fua_import_settings "${slashed(old)}"`, { ...cap.SLOW_COMMAND, until: /Your old settings are in/ });
    if (!/Imported .*setting/.test(said)) faults.push(`${c.name}: the import said "${said.trim().slice(-200)}"`);
    faults = faults.concat(judgeSettings(c.name, c.want, await readSettings(cl, c.want)));
    // [Doruk-Aksoy] The new ini names itself as ours, so importing it is refused and changes nothing.
    const own = await cap.exec(cl, `fua_import_settings "${slashed(path.join(logDir, "fua-bridge.ini"))}"`);
    if (!/ini already/.test(own)) faults.push(`${c.name}: our own ini was not refused: "${own.trim().slice(-200)}"`);
  });
  const text = fs.readFileSync(path.join(logDir, "fua-bridge.ini"), "latin1");
  if (fs.readFileSync(old, "utf8") !== before) faults.push(`${c.name}: the old port's ini was changed`);
  if (!fs.existsSync(path.join(logDir, "fua-bridge-before-import.ini"))) faults.push(`${c.name}: no backup was written`);
  const saved = readIni(text);
  faults = faults.concat(judgeSaved(c.name, saved));

  const iniSections = Object.fromEntries(Object.entries(saved).filter(([name]) => name !== "globalsettings"));
  await withAttached(launch(port, { startCvars: { ...saved.globalsettings, ...MUTE, fullscreen: "false" }, iniSections }), async (cl) => {
    await cap.waitInLevel(cl, cl.scaled(60000));
    faults = faults.concat(judgeSettings(`${c.name} restarted`, c.want, await readSettings(cl, c.want)));
  });
  return faults;
}

// [Doruk-Aksoy] The old ini as the engine's own config, as the browser page starts it, with the computer's own settings left behind.
async function runCarried(c, port) {
  const { GlobalSettings, ...iniSections } = c.ini;
  let faults = [];
  await withAttached(launch(port, { cvars: { ...MUTE, fullscreen: 0 }, startCvars: GlobalSettings, iniSections, extraArgs: ["-fua_importconfig"] }), async (cl) => {
    await cap.waitInLevel(cl, cl.scaled(60000));
    faults = judgeSettings(`${c.name} carried`, c.carried, await readSettings(cl, c.carried));
    const bound = async (key) => cap.exec(cl, `bind "${key}"`);
    faults = faults.concat(judgeKeys(`${c.name} carried`, { j: await bound("j"), comma: await bound(","), t: await bound("t") }));
  });
  return faults;
}

export async function compareConfigImport({ port = 7796 }) {
  const lines = [];
  let failed = 0;
  // [Doruk-Aksoy] Side by side, each on a port and in a folder of its own.
  const results = await Promise.all(CASES.map(async (c, i) => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-import-"));
    try { return (await Promise.all([runCase(c, port + 2 * i, dir), runCarried(c, port + 2 * i + 1)])).flat(); } catch (e) { return [`${c.name}: ${e.message}`]; } finally { fs.rmSync(dir, { recursive: true, force: true }); }
  }));
  results.forEach((faults, i) => {
    for (const fault of faults) lines.push(`FAIL MAP01 ${fault}`);
    if (!faults.length) lines.push(`PASS MAP01 ${CASES[i].name}: settings, keys and a mod's keys came over and stayed, and as the config of a start too`);
    if (faults.length) failed++;
  });
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: nothing here is drawn.
runScenarioIfMain(import.meta.url, () => ({ name: "configimport", sides: [] }), compareConfigImport);
