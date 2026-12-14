// [rc4l] compatmode's presets and COMPLVL's sets (features/mbf21, features/autocompat): exit 0 when every compatmode and every COMPLVL leaves the level's effective compatflags and compatflags2 exactly as UZDoom's, in ours and, with --uzdoom, in UZDoom;
// ours adds compat_fua_voodoocarry to the MBF21 sets, and an ID24 GAMECONF sets it alone.
//
// usage:  node scenarios/compatmodes.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { compareEachLaunch, runScenarioIfMain, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

// [rc4l] UZDoom's bit positions (doomdef.h), which ours share; its VILEGHOSTS is our CORPSEGIBS.
export const COMPATF = Object.freeze({ SHORTTEX: 0, STAIRINDEX: 1, LIMITPAIN: 2, SILENTPICKUP: 3, NO_PASSMOBJ: 4, MAGICSILENCE: 5, WALLRUN: 6,
  NOTOSSDROPS: 7, USEBLOCKING: 8, NODOORLIGHT: 9, RAVENSCROLL: 10, SOUNDTARGET: 11, DEHHEALTH: 12, TRACE: 13, DROPOFF: 14, BOOMSCROLL: 15,
  INVISIBILITY: 16, SILENT_INSTANT_FLOORS: 17, SECTORSOUNDS: 18, MISSILECLIP: 19, CROSSDROPOFF: 20, ANYBOSSDEATH: 21, MINOTAUR: 22,
  MUSHROOM: 23, MBFMONSTERMOVE: 24, VILEGHOSTS: 25, NOBLOCKFRIENDS: 26, SPRITESORT: 27, HITSCAN: 28, LIGHT: 29, POLYOBJ: 30, MASKEDMIDTEX: 31 });
export const COMPATF2 = Object.freeze({ BADANGLES: 0, FLOORMOVE: 1, SOUNDCUTOFF: 2, POINTONLINE: 3, MULTIEXIT: 4, TELEPORT: 5, PUSHWINDOW: 6,
  CHECKSWITCHRANGE: 7, EXPLODE1: 8, EXPLODE2: 9, RAILING: 10, SCRIPTWAIT: 11, AVOID_HAZARDS: 12, STAYONLIFT: 13, NOMBF21: 14, VOODOO_ZOMBIES: 15,
  NOACSARGCHECK: 17, NOVDOLLLOCKMSG: 18, EMULATEMIKOPORTALS: 19, RESERVEDLINEFLAG: 20, TRANSFERSECRET: 21, NOSOULCEILBOUNCE: 22,
  HITSCANSWITCHES: 23, MONSTERPROJLINES: 24, INFINITEMELEE: 25, BOOMUSEBLOCKING: 26, BOOMSCROLLSTRICT: 27, NOCOUNTLOST: 28, FUA_VOODOOCARRY: 30 });

// [rc4l] A flag word as the engines print it, a signed 32-bit int, from the names of its bits.
export function word(bits, names) {
  return names.reduce((w, n) => {
    if (!(n in bits)) throw new Error(`no compat bit ${n}`);
    return w | (1 << bits[n]);
  }, 0) | 0;
}

const flags = (v, w) => ({ compatflags: word(COMPATF, v), compatflags2: word(COMPATF2, w) });

// [rc4l] UZDoom's compatmode presets (d_main.cpp at a8e7a7c9c9, after uzdoom@bc76062a78).
const BOOM2 = ["HITSCANSWITCHES", "INFINITEMELEE", "BOOMUSEBLOCKING", "BOOMSCROLLSTRICT"];
export const PRESETS = [
  flags([], []),
  flags(["SHORTTEX", "STAIRINDEX", "USEBLOCKING", "NODOORLIGHT", "SPRITESORT", "TRACE", "MISSILECLIP", "SOUNDTARGET", "DEHHEALTH", "CROSSDROPOFF", "LIGHT", "MASKEDMIDTEX"],
    ["FLOORMOVE", "EXPLODE1", "RESERVEDLINEFLAG", "HITSCANSWITCHES", "INFINITEMELEE", "NOSOULCEILBOUNCE"]),
  flags(["SHORTTEX", "STAIRINDEX", "USEBLOCKING", "NODOORLIGHT", "SPRITESORT", "TRACE", "MISSILECLIP", "SOUNDTARGET", "NO_PASSMOBJ", "LIMITPAIN", "DEHHEALTH",
    "INVISIBILITY", "CROSSDROPOFF", "VILEGHOSTS", "HITSCAN", "WALLRUN", "NOTOSSDROPS", "LIGHT", "MASKEDMIDTEX"],
    ["BADANGLES", "FLOORMOVE", "POINTONLINE", "EXPLODE2", "VOODOO_ZOMBIES", "EMULATEMIKOPORTALS", "RESERVEDLINEFLAG", "HITSCANSWITCHES", "MONSTERPROJLINES",
      "INFINITEMELEE", "NOSOULCEILBOUNCE"]),
  flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "MASKEDMIDTEX"], ["EXPLODE1", "RESERVEDLINEFLAG", "TRANSFERSECRET", ...BOOM2, "NOSOULCEILBOUNCE"]),
  flags(["SOUNDTARGET", "LIGHT"], ["MULTIEXIT", "TELEPORT", "PUSHWINDOW", "CHECKSWITCHRANGE", "RESERVEDLINEFLAG", "TRANSFERSECRET"]),
  flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "MUSHROOM", "MBFMONSTERMOVE", "NOBLOCKFRIENDS", "MASKEDMIDTEX"],
    ["EXPLODE1", "AVOID_HAZARDS", "STAYONLIFT", "RESERVEDLINEFLAG", "TRANSFERSECRET", ...BOOM2, "NOSOULCEILBOUNCE"]),
  flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "NO_PASSMOBJ", "INVISIBILITY", "HITSCAN", "WALLRUN", "NOTOSSDROPS", "MASKEDMIDTEX"],
    ["POINTONLINE", "EXPLODE2", "EMULATEMIKOPORTALS", "RESERVEDLINEFLAG", "TRANSFERSECRET", "MONSTERPROJLINES", ...BOOM2, "NOSOULCEILBOUNCE"]),
  flags(["NOBLOCKFRIENDS", "MBFMONSTERMOVE", "INVISIBILITY", "NOTOSSDROPS", "MUSHROOM", "NO_PASSMOBJ", "BOOMSCROLL", "WALLRUN", "TRACE", "HITSCAN", "MISSILECLIP",
    "MASKEDMIDTEX", "SOUNDTARGET"], ["POINTONLINE", "EXPLODE1", "EXPLODE2", "AVOID_HAZARDS", "STAYONLIFT", "RESERVEDLINEFLAG", "EMULATEMIKOPORTALS", "TRANSFERSECRET",
    "MONSTERPROJLINES", ...BOOM2, "NOSOULCEILBOUNCE"]),
  flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "CROSSDROPOFF", "MUSHROOM", "MBFMONSTERMOVE", "NOBLOCKFRIENDS", "MASKEDMIDTEX"],
    ["EXPLODE1", "AVOID_HAZARDS", "STAYONLIFT", "RESERVEDLINEFLAG", "TRANSFERSECRET", ...BOOM2]),
  flags(["NOBLOCKFRIENDS", "MBFMONSTERMOVE", "INVISIBILITY", "NOTOSSDROPS", "MUSHROOM", "NO_PASSMOBJ", "BOOMSCROLL", "WALLRUN", "TRACE", "HITSCAN", "MISSILECLIP",
    "CROSSDROPOFF", "MASKEDMIDTEX", "SOUNDTARGET"],
    ["POINTONLINE", "EXPLODE1", "EXPLODE2", "AVOID_HAZARDS", "STAYONLIFT", "RESERVEDLINEFLAG", "EMULATEMIKOPORTALS", "TRANSFERSECRET", "MONSTERPROJLINES", ...BOOM2]),
];

// [rc4l] UZDoom's COMPLVL sets (g_mapinfo.cpp at a8e7a7c9c9), which every map takes, the base game's too since uzdoom@a241ab97f8.
const BOOM_COMPLVL2 = ["HITSCANSWITCHES", "MONSTERPROJLINES", "INFINITEMELEE", "BOOMUSEBLOCKING", "BOOMSCROLLSTRICT"];
export const COMPLVLS = {
  vanilla: flags(["SHORTTEX", "STAIRINDEX", "USEBLOCKING", "NODOORLIGHT", "SPRITESORT", "TRACE", "MISSILECLIP", "SOUNDTARGET", "DEHHEALTH", "CROSSDROPOFF", "LIGHT",
    "MASKEDMIDTEX", "LIMITPAIN", "INVISIBILITY", "VILEGHOSTS"],
    ["FLOORMOVE", "EXPLODE1", "POINTONLINE", "EMULATEMIKOPORTALS", "RESERVEDLINEFLAG", "HITSCANSWITCHES", "MONSTERPROJLINES", "INFINITEMELEE", "NOSOULCEILBOUNCE"]),
  boom: flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "MASKEDMIDTEX", "INVISIBILITY"],
    ["EXPLODE1", "POINTONLINE", "EMULATEMIKOPORTALS", "TRANSFERSECRET", "RESERVEDLINEFLAG", ...BOOM_COMPLVL2, "NOSOULCEILBOUNCE"]),
  mbf: flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "MUSHROOM", "MBFMONSTERMOVE", "NOBLOCKFRIENDS", "MASKEDMIDTEX", "INVISIBILITY"],
    ["EXPLODE1", "AVOID_HAZARDS", "STAYONLIFT", "POINTONLINE", "TRANSFERSECRET", "RESERVEDLINEFLAG", ...BOOM_COMPLVL2, "NOSOULCEILBOUNCE", "EMULATEMIKOPORTALS"]),
  mbf21: flags(["TRACE", "SOUNDTARGET", "BOOMSCROLL", "MISSILECLIP", "CROSSDROPOFF", "MUSHROOM", "MBFMONSTERMOVE", "NOBLOCKFRIENDS", "MASKEDMIDTEX", "INVISIBILITY"],
    ["EXPLODE1", "AVOID_HAZARDS", "STAYONLIFT", "POINTONLINE", "TRANSFERSECRET", "RESERVEDLINEFLAG", ...BOOM_COMPLVL2, "EMULATEMIKOPORTALS"]),
};

// [Doruk-Aksoy] Ours alone: MBF21's voodoo doll carry, which the MBF21 compatmodes and COMPLVL add to UZDoom's sets.
export const VOODOO_CARRY = word(COMPATF2, ["FUA_VOODOOCARRY"]);
export const MBF21_PRESETS = [8, 9];
const complvlWhose = (level) => (level === "mbf21" ? "UZDoom's with the voodoo carry" : "UZDoom's");
const withCarry = (want) => ({ ...want, compatflags2: (want.compatflags2 | VOODOO_CARRY) | 0 });
export const oursPreset = (mode) => (MBF21_PRESETS.includes(mode) ? withCarry(PRESETS[mode]) : PRESETS[mode]);
export const oursComplvl = (level) => (level === "mbf21" ? withCarry(COMPLVLS[level]) : COMPLVLS[level]);

// [Doruk-Aksoy] Legacy of Rust's GAMECONF, whose ID24 executable lends only MBF21's voodoo doll carry, as UZDoom reads no GAMECONF.
export const GAMECONF = JSON.stringify({ type: "gameconf", version: "1.0.0", metadata: {}, data: { title: "Compat", iwad: "doom2.wad", executable: "id24", mode: "commercial" } });
export const GAMECONF_FLAGS = { compatflags: 0, compatflags2: VOODOO_CARRY };

// [Doruk-Aksoy] uzdoom@a241ab97f8: a lump saved with its line end, on a map only the base game defines, which takes the level as well.
export const BASE_COMPLVL = { lump: "mbf21\r\n", level: "mbf21" };

// [rc4l] A bare room, so no per-map compatibility entry matches it.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  return m;
}

// [rc4l] UZDoom's probe: the level's effective flags each time a map loads.
export const PROBE = `version "4.10"\nclass ZxCompatProbe : StaticEventHandler { override void WorldLoaded(WorldEvent e) { Console.Printf("zxcompat %d %d", level.compatflags, level.compatflags2); } }\n`;

export function buildPk3({ complvl = null, probe = false, defineMap = true, gameconf = null } = {}) {
  const mapinfo = (probe ? 'GameInfo { AddEventHandlers = "ZxCompatProbe" }\n' : "") + (complvl && defineMap ? 'map MAP01 "Compat" { }\n' : "");
  return pk3([
    { name: "maps/MAP01.wad", data: wad(doomMapLumps("MAP01", buildMap())) },
    ...(complvl ? [{ name: "complvl.txt", data: complvl }] : []),
    ...(gameconf ? [{ name: "gameconf.json", data: gameconf }] : []),
    ...(mapinfo ? [{ name: "mapinfo.txt", data: mapinfo }] : []),
    ...(probe ? [{ name: "zscript.txt", data: PROBE }] : []),
  ]);
}

// [rc4l] Each flag word that differs from UZDoom's, named with both values, or null when both match.
export function judgeFlags(label, got, want, whose = "UZDoom's") {
  if (!got) return `${label}: never read`;
  const off = ["compatflags", "compatflags2"].filter((k) => (got[k] | 0) !== want[k]);
  return off.length ? `${label}: ${off.map((k) => `${k} ${got[k] | 0}, ${whose} ${want[k]}`).join(", ")}` : null;
}

const verdict = (label, faults, what) => (faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${what} as in UZDoom`, failed: 0 });

async function readLevel(c) {
  const t = await c.rpc("sim.tic", {}).catch(() => null);
  return t && t.compatflags !== undefined ? { compatflags: t.compatflags, compatflags2: t.compatflags2 } : null;
}

// [rc4l] The cvars' values in a console answer, read in order, as both engines print them.
export function readCvars(text) {
  const vals = [...String(text).matchAll(/"(compatflags2?)" is "(-?\d+)"/g)];
  const out = [];
  for (let i = 0; i + 1 < vals.length; i += 2) out.push({ [vals[i][1]]: Number(vals[i][2]), [vals[i + 1][1]]: Number(vals[i + 1][2]) });
  return out;
}

// [rc4l] Every preset set from the console and its cvars read back, as UZDoom applies a preset only from its console.
async function judgePresets(c, label) {
  const faults = [];
  for (let mode = 0; mode < PRESETS.length; mode++) {
    await cap.exec(c, `compatmode ${mode}`);
    const text = (await cap.exec(c, "compatflags", { quietMs: 150 })) + (await cap.exec(c, "compatflags2", { quietMs: 150 }));
    const fault = judgeFlags(`compatmode ${mode}`, readCvars(text)[0], oursPreset(mode), MBF21_PRESETS.includes(mode) ? "UZDoom's with the voodoo carry" : "UZDoom's");
    if (fault) faults.push(fault);
  }
  return verdict(label, faults, `all ${PRESETS.length} compatmodes`);
}

export async function compareCases(opts) {
  const lines = [];
  let failed = 0;
  const run = async (name, wadBuf, judge) => {
    const r = await compareEachLaunch({ ...opts, name: `compatmodes-${name}`, wad: wadBuf, maps: ["MAP01"], sides: [{ name }], judgeLaunch: (c, inst, label) => judge(c, label) });
    lines.push(...r.lines);
    failed += r.failed;
  };
  await run("presets", buildPk3(), judgePresets);
  for (const [level, want] of Object.entries(COMPLVLS))
    await run(`complvl-${level}`, buildPk3({ complvl: level }), async (c, label) => verdict(label, [judgeFlags(`COMPLVL ${level}`, await readLevel(c), oursComplvl(level), complvlWhose(level))].filter(Boolean), `COMPLVL ${level}`));
  await run("complvl-base", buildPk3({ complvl: BASE_COMPLVL.lump, defineMap: false }), async (c, label) =>
    verdict(label, [judgeFlags("COMPLVL on a base map", await readLevel(c), oursComplvl(BASE_COMPLVL.level), complvlWhose(BASE_COMPLVL.level))].filter(Boolean), "COMPLVL on a base map"));
  await run("gameconf-id24", buildPk3({ gameconf: GAMECONF }), async (c, label) => {
    const fault = judgeFlags("an ID24 GAMECONF", await readLevel(c), GAMECONF_FLAGS, "ours alone");
    return fault ? { line: `FAIL ${label}: ${fault}`, failed: 1 } : { line: `PASS ${label}: an ID24 GAMECONF adds only the voodoo carry`, failed: 0 };
  });
  return { lines, failed };
}

// [rc4l] The probe's readings from a UZDoom log, in load order.
export function readProbe(log) {
  return [...String(log).matchAll(/zxcompat (-?\d+) (-?\d+)/g)].map((m) => ({ compatflags: Number(m[1]), compatflags2: Number(m[2]) }));
}

// [rc4l] UZDoom's chain: every preset from the console, each followed by its cvars printed.
export function presetChain() {
  return ["wait 3", ...[...PRESETS.keys()].map((mode) => `compatmode ${mode};wait 2;compatflags;compatflags2`), "quit"].join(";");
}

export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "compatmodes-uz-")), run = runUzdoom } = {}) {
  const launch = (name, buf, chain) => {
    const file = path.join(dir, `${name}.pk3`);
    fs.writeFileSync(file, buf);
    return run({ pk3: file, map: "MAP01", chain, dir: path.join(dir, name), timeoutMs: 60000 });
  };
  const presets = readCvars(launch("presets", buildPk3(), presetChain()));
  const faults = PRESETS.map((want, mode) => judgeFlags(`compatmode ${mode}`, presets[mode], want));
  for (const [level, want] of Object.entries(COMPLVLS))
    faults.push(judgeFlags(`COMPLVL ${level}`, readProbe(launch(`complvl-${level}`, buildPk3({ complvl: level, probe: true }), "wait 3;quit"))[0], want));
  faults.push(judgeFlags("COMPLVL on a base map", readProbe(launch("complvl-base", buildPk3({ complvl: BASE_COMPLVL.lump, probe: true, defineMap: false }), "wait 3;quit"))[0],
    COMPLVLS[BASE_COMPLVL.level]));
  const bad = faults.filter(Boolean);
  return { line: bad.length ? `FAIL uzdoom: ${bad.join("; ")}` : `PASS uzdoom: ${PRESETS.length} compatmodes and ${Object.keys(COMPLVLS).length + 1} COMPLVLs as expected`, failed: bad.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "compatmodes", maps: ["MAP01"] }), compareCases);
}
