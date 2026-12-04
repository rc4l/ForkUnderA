// [Doruk-Aksoy] DF_NO_HEALTH and DF_NO_ARMOR go by UZDoom's INVENTORY.ISHEALTH and ISARMOR flags (features/decorate-uzdoom): exit 0 when, under each
// dmflag with alwaysapplydmflags, the map's flagged items are gone and every other one stays, offline, on a server and in UZDoom.
//
// usage:  node scenarios/dmflagitems.mjs [--uzdoom]   (--uzdoom runs both settings in a UZDoom build instead)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, checksScript, counterValue, judgeChecksCounter, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_dmflagitems";
export const STRINGS = [COUNTER_CVAR];

// [Doruk-Aksoy] Items of the scenario's own: flagged without being Health or Armor, a HealthPickup (which UZDoom flags), and one with neither flag.
export const DECORATE = `actor ZxHealthThing : Inventory 31950
{
\t+INVENTORY.ISHEALTH
\tStates
\t{
\tSpawn:
\t\tMEDI A -1
\t\tStop
\t}
}
actor ZxArmorThing : Inventory 31951
{
\t+INVENTORY.ISARMOR
\tStates
\t{
\tSpawn:
\t\tARM1 A -1
\t\tStop
\t}
}
actor ZxFlask : HealthPickup 31952
{
\tHealth 25
\tStates
\t{
\tSpawn:
\t\tSTIM A -1
\t\tStop
\t}
}
actor ZxPlainThing : Inventory 31953
{
\tStates
\t{
\tSpawn:
\t\tCLIP A -1
\t\tStop
\t}
}
`;

// [Doruk-Aksoy] Each item: its name, editor number, tid, and whether it is health and armor.
export const ITEMS = [
  ["Stimpack", 2011, 31, "health"], ["Medikit", 2012, 32, "health"], ["HealthBonus", 2014, 33, "health"], ["Soulsphere", 2013, 34, "health"],
  ["Berserk", 2023, 35, "health"], ["Megasphere", 83, 36, "both"], ["GreenArmor", 2018, 37, "armor"], ["ArmorBonus", 2015, 38, "armor"],
  ["ZxHealthThing", 31950, 39, "health"], ["ZxArmorThing", 31951, 40, "armor"], ["ZxFlask", 31952, 41, "health"],
  ["Clip", 2007, 42, "neither"], ["BlueCard", 5, 43, "neither"], ["ZxPlainThing", 31953, 44, "neither"],
];

// [Doruk-Aksoy] The two settings: which kind each removes.
export const SETTINGS = { nohealth: { cvar: "sv_nohealth", removes: ["health", "both"] }, noarmor: { cvar: "sv_noarmor", removes: ["armor", "both"] } };

// [Doruk-Aksoy] Each item's check under a setting: gone when the setting removes its kind, there otherwise.
export function checksFor(setting) {
  const removes = SETTINGS[setting].removes;
  return ITEMS.map(([name, , tid, kind]) => [`${name} ${removes.includes(kind) ? "removed" : "kept"} under ${SETTINGS[setting].cvar}`, "count", tid, removes.includes(kind) ? 0 : 1]);
}

const READ = { count: (tid) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tid, PCD.THINGCOUNT] };

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[256, 64], [384, 64]]);
  ITEMS.forEach(([, type, id], i) => m.thing({ x: 96 + 64 * (i % 14), y: 384, angle: 0, type, id }));
  return m;
}

// [Doruk-Aksoy] Script n+1 checks setting n's answers, so one map serves both.
export const buildItemsPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts(Object.keys(SETTINGS).map((s, i) => ({ code: (at) => checksScript(checksFor(s), READ, { at }), open: false, number: i + 1 })), STRINGS) })) },
  { name: "decorate.txt", data: DECORATE },
  { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
]);

const settingOf = (name) => Object.keys(SETTINGS).find((s) => String(name).includes(s));

// [Doruk-Aksoy] Pukes the setting's checks once the map is up, then reads the counter.
async function runChecks(c, setting, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(c, 5);
  await exec(c, `puke ${Object.keys(SETTINGS).indexOf(setting) + 1}`);
  await waitTics(c, 3);
  return judgeChecksCounter(checksFor(setting), counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

const PASS = (setting) => `each flagged item removed under ${SETTINGS[setting].cvar} and every other kept`;

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  // [Doruk-Aksoy] Read off the side's own field, since an API pass renames the side it keeps.
  const setting = files.side?.setting ?? settingOf(files.side?.name);
  const faults = await runChecks(c, setting, deps);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${PASS(setting)}`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const setting = settingOf(deps.config?.name);
  const faults = (await runChecks(set.server.c, setting, deps)).map((f) => `the server: ${f}`);
  return result(label, faults, `${PASS(setting)} on the server`);
}

const dmflags = (setting) => ({ alwaysapplydmflags: 1, [SETTINGS[setting].cvar]: 1 });
export const SIDES = Object.keys(SETTINGS).map((s) => ({ name: s, setting: s, launchCvars: { ...MUTE, ...dmflags(s) } }));
// [Doruk-Aksoy] The legacy netcode under one setting and the snapshot overhaul under the other.
export const CONFIGS = [{ name: "lan-nohealth", players: 1, observers: 0, serverCvars: dmflags("nohealth") },
  { name: "snap-noarmor", players: 1, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, ...dmflags("noarmor") } }];

// [Doruk-Aksoy] One UZDoom run a setting, each printing its counter after its checks.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "dmflagitems-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "dmflagitems-uz.pk3");
  fs.writeFileSync(file, buildItemsPk3());
  const faults = Object.keys(SETTINGS).flatMap((s, i) => {
    const extra = Object.entries(dmflags(s)).flatMap(([k, v]) => [`+${k}`, String(v)]);
    const log = run({ pk3: file, map: "MAP01", chain: `wait 5;puke ${i + 1};wait 3;${COUNTER_CVAR};quit`, dir: path.join(dir, s), extra });
    return judgeChecksCounter(checksFor(s), counterValue(log, COUNTER_CVAR)).map((f) => `${s}: ${f}`);
  });
  return { line: faults.length ? `FAIL uzdoom: ${faults.join("; ")}` : "PASS uzdoom: both settings remove the flagged items alone", failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "dmflagitems", wad: buildItemsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
