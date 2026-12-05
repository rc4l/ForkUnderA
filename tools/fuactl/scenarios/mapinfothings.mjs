// [Doruk-Aksoy] MAPINFO's say over map things and their sounds (features/mapinfo-mapthings), and GAMEINFO's speeds and defaultmap's brightfog: exit 0 when DoomEdNums entries give a thing every arg in order, a
// special by name, only the args before `+`, and every skill with noskillflags; a skill's SpawnMulti and SpawnMultiCoopOnly spawn the cooperative things in
// single player, as in UZDoom; and a map's compat_soundcutoff stops a removed actor's sound where another map leaves it playing where the actor was, which UZDoom's
// S_RelinkSound never sees (it reads the compatflags2 cvar alone) and the UZDoom side, run with -nosound, does not judge; GAMEINFO's normforwardmove and
// normsidemove set the moves a player sends, and a map takes defaultmap's brightfog or leaves it to the player, read from sim.tic on our side.
//
// usage:  node scenarios/mapinfothings.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { silentWav } from "./netmusic.mjs";
import * as cap from "../src/capture.mjs";

const DOOR_OPEN = 11, ACS_EXECUTE = 80;
const NO_SKILLS = { skill1: false, skill2: false, skill3: false, skill4: false, skill5: false };

// [Doruk-Aksoy] A probe that logs its tid, special and args on its first tic, so one removed at level start never logs, and one that plays a long sound and is removed.
export const DECORATE = `actor ZxEdProbe
{
  +NOINTERACTION
  states
  {
  Spawn:
    TNT1 A 1
    TNT1 A 0 A_Log("zxed")
    TNT1 A 0 A_LogInt(tid)
    TNT1 A 0 A_LogInt(special)
    TNT1 A 0 A_LogInt(args[0])
    TNT1 A 0 A_LogInt(args[1])
    TNT1 A 0 A_LogInt(args[2])
    TNT1 A 0 A_LogInt(args[3])
    TNT1 A 0 A_LogInt(args[4])
    TNT1 A -1
    stop
  }
}
actor ZxCutProbe 30960
{
  +NOINTERACTION
  states
  {
  Spawn:
    TNT1 A 1
    TNT1 A 5 A_PlaySound("zx/long", CHAN_BODY)
    stop
  }
}
`;

export const MAPINFO = `DoomEdNums
{
  30950 = ZxEdProbe, 1, 2, 3, 4, 5
  30951 = ZxEdProbe, 7, +
  30952 = ZxEdProbe, Door_Open, 7, 16
  30953 = ZxEdProbe, noskillflags
  30954 = ZxEdProbe
}
skill zxmulti { SpawnFilter = Normal SpawnMulti Name = "ZX Multi" }
skill zxcoop { SpawnFilter = Normal SpawnMultiCoopOnly Name = "ZX Coop" }
GameInfo { normforwardmove = 32, 64 normsidemove = 28, 56 }
defaultmap { brightfog = 1 }
map MAP01 "Things" { compat_soundcutoff = 1 }
map MAP02 "Game types" { }
defaultmap { fogdensity = 100 }
map MAP03 "Orphans" { }
`;

// [Doruk-Aksoy] What sim.tic must read: GAMEINFO's walk and run moves, MAP01's brightfog taken from the first defaultmap, and MAP03's left to the player.
export const MOVES = { forwardmove: [32, 64], sidemove: [28, 56] };
export const BRIGHTFOG = { things: 1, orphan: -1 };

// [Doruk-Aksoy] What each probe on MAP01 must log, by tid: its special and args, or null for one that must not spawn.
export const THINGS = [
  { tid: 1, type: 30950, special: ACS_EXECUTE, args: [9, 9, 9, 9, 9], want: [0, 1, 2, 3, 4, 5], what: "every arg in order" },
  { tid: 2, type: 30951, special: ACS_EXECUTE, args: [9, 8, 7, 6, 5], want: [0, 7, 8, 7, 6, 5], what: "the args before + and the map's after" },
  { tid: 3, type: 30952, special: ACS_EXECUTE, args: [9, 9, 9, 9, 9], want: [DOOR_OPEN, 7, 16, 0, 0, 0], what: "a special by name" },
  { tid: 4, type: 30953, special: ACS_EXECUTE, args: [1, 1, 1, 1, 1], skills: NO_SKILLS, want: [ACS_EXECUTE, 1, 1, 1, 1, 1], what: "noskillflags on no skill" },
  { tid: 5, type: 30954, special: ACS_EXECUTE, args: [2, 2, 2, 2, 2], skills: NO_SKILLS, want: null, what: "a plain entry on no skill" },
  { tid: 6, type: 30954, special: ACS_EXECUTE, args: [4, 4, 4, 4, 4], want: [ACS_EXECUTE, 4, 4, 4, 4, 4], what: "a plain entry keeping the map's args" },
];

// [Doruk-Aksoy] MAP02's probes for the game types: single player only, cooperative only, and both.
export const GAMETYPES = [{ tid: 21, single: true, coop: false }, { tid: 22, single: false, coop: true }, { tid: 23, single: true, coop: true }];

// [Doruk-Aksoy] Each skill's run of MAP02, the skill's number (Doom's five, then the two above), and the tids it must spawn.
export const SKILL_RUNS = [
  { name: "multi", skill: 5, want: [21, 22, 23] },
  { name: "coop", skill: 6, want: [22, 23] },
  { name: "normal", skill: 2, want: [21, 23] },
];

function room() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  return m;
}

export function buildPk3() {
  const things = room();
  THINGS.forEach((t, i) => {
    const [arg0, arg1, arg2, arg3, arg4] = t.args;
    things.thing({ x: 128 + i * 48, y: 256, type: t.type, id: t.tid, special: t.special, arg0, arg1, arg2, arg3, arg4, dm: false, ...(t.skills || {}) });
  });
  things.thing({ x: 256, y: 400, type: 30960 });
  const types = room();
  GAMETYPES.forEach((g, i) => types.thing({ x: 128 + i * 64, y: 256, type: 30954, id: g.tid, single: g.single, coop: g.coop, dm: false }));
  const orphans = room();
  orphans.thing({ x: 256, y: 400, type: 30960 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", things)) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", types)) },
    { name: "maps/MAP03.wad", data: wad(mapLumps("MAP03", orphans)) },
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "sndinfo.txt", data: "zx/long zxlong\n" },
    { name: "sounds/zxlong.wav", data: silentWav(10) },
  ]);
}

// [Doruk-Aksoy] The steps after MAP01 is up, each a mark, a skill and a map, then MAP03's sounds; the same for both engines.
export const STEPS = [
  ...SKILL_RUNS.map((r) => ({ mark: r.name, commands: [`skill ${r.skill}`, "map MAP02"] })),
  { mark: "orphan", commands: ["skill 2", "map MAP03"] },
];

// [Doruk-Aksoy] A console log split at each `zxmark NAME` echo: { name: text }, MAP01's before the first under "things".
export function sections(text) {
  const out = {};
  const parts = String(text).split(/^zxmark (\S+)\s*$/m);
  out.things = parts[0];
  for (let i = 1; i + 1 < parts.length; i += 2) out[parts[i]] = parts[i + 1];
  return out;
}

// [Doruk-Aksoy] Each probe's log in a section, by tid: [special, arg0..arg4].
export function probes(text) {
  const out = {};
  for (const m of String(text).matchAll(/^zxed\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)\s*\r?\n(-?\d+)/gm)) {
    out[Number(m[1])] = m.slice(2, 8).map(Number);
  }
  return out;
}

const longSounds = (text) => (String(text).match(/^zx\/long at /gm) || []).length;

// [Doruk-Aksoy] Every way sim.tic's readings, by section, differ from what GAMEINFO and MAPINFO ask.
export function judgeTics(tics) {
  const faults = [];
  const first = tics.things;
  if (!first) return ["sim.tic never read"];
  for (const [k, want] of Object.entries(MOVES)) if (String(first[k]) !== String(want)) faults.push(`${k} ${first[k]}, not ${want}`);
  for (const [mark, want] of Object.entries(BRIGHTFOG)) if (tics[mark]?.mapbrightfog !== want) faults.push(`${mark}'s map brightfog ${tics[mark]?.mapbrightfog}, not ${want}`);
  return faults;
}

// [Doruk-Aksoy] Every way a log differs from what MAPINFO asks, its sounds too unless `sounds` is false.
export function judgeLog(text, { sounds = true } = {}) {
  const s = sections(text);
  const faults = [];
  const seen = probes(s.things);
  for (const t of THINGS) {
    const got = seen[t.tid];
    if (t.want === null) { if (got) faults.push(`${t.what}: spawned`); continue; }
    if (!got) faults.push(`${t.what}: never spawned`);
    else if (got.join() !== t.want.join()) faults.push(`${t.what}: special and args ${got.join(" ")}, not ${t.want.join(" ")}`);
  }
  const cut = longSounds(s.things);
  if (sounds && cut !== 0) faults.push(`compat_soundcutoff left ${cut} sound playing`);
  for (const r of SKILL_RUNS) {
    if (s[r.name] === undefined) { faults.push(`no ${r.name} run`); continue; }
    const tids = Object.keys(probes(s[r.name])).map(Number).sort((a, b) => a - b);
    if (tids.join() !== r.want.join()) faults.push(`skill ${r.name} spawned ${tids.join(",") || "none"}, not ${r.want.join(",")}`);
  }
  const orphans = longSounds(s.orphan);
  if (sounds && orphans !== 1) faults.push(`without compat_soundcutoff ${orphans} sounds played on, not 1`);
  return faults;
}

const verdict = (label, faults, what) => (faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${what}`, failed: 0 });
const THINGS_PASS = `${THINGS.length} DoomEdNums probes and ${SKILL_RUNS.length} skills' game types as in UZDoom`;

export async function judgeLaunch(c, inst, label) {
  const heard = cap.listen(c);
  const tics = {};
  const read = async (mark) => { tics[mark] = await c.rpc("sim.tic", {}).catch(() => null); };
  try {
    await cap.exec(c, "skill 2", { quietMs: 150 });
    await cap.exec(c, "map MAP01", { quietMs: 200 });
    await cap.waitInLevel(c, undefined, { pressThrough: true });
    await cap.waitTics(c, 40);
    await cap.exec(c, "listsoundchannels", { quietMs: 300 });
    await read("things");
    for (const step of STEPS) {
      await cap.exec(c, `echo zxmark ${step.mark}`, { quietMs: 150 });
      for (const command of step.commands) await cap.exec(c, command, { quietMs: 200 });
      await cap.waitInLevel(c, undefined, { pressThrough: true });
      await cap.waitTics(c, 40);
      if (step.mark === "orphan") await cap.exec(c, "listsoundchannels", { quietMs: 300 });
      await read(step.mark);
    }
  } finally { heard.off(); }
  return verdict(label, [...judgeLog(heard.text()), ...judgeTics(tics)], `${THINGS_PASS}, and compat_soundcutoff, brightfog and the GAMEINFO speeds`);
}

// [Doruk-Aksoy] UZDoom's chain: the same steps, each map given time to tick before the next; its listsoundchannels list nothing under -nosound.
export function uzdoomChain() {
  return ["wait 40", "listsoundchannels", ...STEPS.flatMap((s) => [`echo zxmark ${s.mark}`, ...s.commands, "wait 40", ...(s.mark === "orphan" ? ["listsoundchannels"] : [])]), "quit"].join(";");
}

export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "mapinfothings-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "mapinfothings.pk3");
  fs.writeFileSync(file, buildPk3());
  const log = run({ pk3: file, map: "MAP01", chain: uzdoomChain(), dir: path.join(dir, "run"), extra: ["+skill", 2], timeoutMs: 60000 });
  return verdict("uzdoom", judgeLog(log, { sounds: false }), THINGS_PASS);
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "mapinfothings", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
}
