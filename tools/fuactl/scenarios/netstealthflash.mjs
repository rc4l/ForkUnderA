// [Kaori-Chani] A stealth actor a server's script hurts, hosted with a player and an observer: exit 0 when each client reads it invisible, then flashed opaque, then faded back within two seconds, as the server does; under the snapshot netcode its mirror's alpha, which the render word alone carries at level 3, where legacy's FlashStealthMonster is suppressed.
//
// usage:  node scenarios/netstealthflash.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "BROWN1" };
const STEALTH = 20142;
export const TID = 1;

// [Kaori-Chani] Not NOINTERACTION, whose Tick skips the stealth fade; invisible until hurt, and too healthy to die of it.
export const DECORATE = `Actor ZXStealth ${STEALTH}
{
  Radius 16
  Height 56
  Health 100000
  +SHOOTABLE
  +NOGRAVITY
  +NOBLOOD
  +STEALTH
  RenderStyle Translucent
  Alpha 0
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}
`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
  m.thing({ x: 512, y: 320, angle: 270, type: STEALTH, id: TID });
  for (const [type, x] of [[1, 384], [2, 512], [3, 640]]) m.thing({ x, y: 64, angle: 90, type });
  return m;
}

// [Kaori-Chani] Script 1 hurts it by one point, which P_DamageMobj answers by setting it opaque to fade back out.
export const SCRIPTS = [{ open: false, number: 1, code: [...callSpecial(SPECIAL.Thing_Damage, [TID, 1, 0]), PCD.TERMINATE] }];

export function buildNetStealthFlashPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts(SCRIPTS, []) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: `map MAP01 "Stealth room"\n{\n}\n` },
  ]);
}

// [Kaori-Chani] Long enough for the mirrors to exist before the first read.
export const SETTLE_TICS = 70;
// [Kaori-Chani] The fade from opaque takes 24 tics at 1.5/35 a tic; two seconds of reads, one every two tics, holds it and a client's lag.
export const WINDOW_TICS = 70, SAMPLE_TICS = 2;
// [Kaori-Chani] Invisible is at most a 63rd above 0, and the fade stays past 0.25 for its first 17 tics, so a flash is seen however late after the hit the first read lands (Runner A's server read 0.529 first, 11 tics in).
export const FLOOR_MAX = 0.02, PEAK_MIN = 0.25;

// [Kaori-Chani] One instance's stealth actor's alpha, its mirror's under the snapshot, null where it holds none.
export function alphaOf(actors, mirror = false) {
  const r = (actors || []).find((row) => row.c === "ZXStealth" && (!mirror || row.mirror === 1));
  return r ? (r.alpha ?? 1) : null;
}

// [Kaori-Chani] What is wrong with one instance's reads: the first before the hit, the rest after it.
export function judgeFlash(samples, { mirror = false } = {}) {
  if (samples.some((a) => a === null)) return [`holds no ${mirror ? "mirror of the " : ""}stealth actor`];
  const [before, ...after] = samples;
  const peak = Math.max(...after), last = after[after.length - 1];
  const faults = [];
  if (before > FLOOR_MAX) faults.push(`visible before the hit, alpha ${before}`);
  if (peak < PEAK_MIN) faults.push(`never flashed, peak ${peak}`);
  if (last > FLOOR_MAX) faults.push(`still visible at the end, alpha ${last}`);
  if (faults.length) faults.push(`read ${samples.join(", ")}`);
  return faults;
}

export async function judgeNetplay(set, label = "MAP01", { config = {} } = {}, deps = {}) {
  const { rows = actorsOf } = deps;
  // [Kaori-Chani] The snapshot is on unless a config turns it off, as the engine's own default is: a config with no cvars is not legacy.
  const cvars = config.serverCvars || {};
  const mirror = cvars.fua_snap !== 0;
  const sc = set.server.c;
  const members = [{ name: "server", c: sc, extra: {}, mirror: false },
    ...set.clients.map((c) => ({ name: `${c.role} player ${c.player}`, c: c.c, extra: mirror ? { mirrors: 1 } : {}, mirror }))];
  const reads = new Map(members.map((m) => [m.name, []]));
  // [Kaori-Chani] Every member read at once, since three reads in turn put about four tics between samples.
  const sample = async () => {
    const got = await Promise.all(members.map(async (m) => alphaOf(await rows(m.c, m.extra), m.mirror)));
    members.forEach((m, i) => reads.get(m.name).push(got[i]));
  };
  await cap.waitTics(sc, SETTLE_TICS);
  await sample();
  // [Kaori-Chani] No wait for quiet, whose default 220 ms is eight tics of the fade gone before the first read.
  await cap.exec(sc, "puke 1", { quietMs: 0 });
  for (let t = 0; t < WINDOW_TICS; t += SAMPLE_TICS) {
    await cap.waitTics(sc, SAMPLE_TICS);
    await sample();
  }
  const lines = members.map((m) => {
    const f = judgeFlash(reads.get(m.name), { mirror: m.mirror });
    return f.length ? `FAIL ${label} ${m.name}: ${f.join("; ")}` : `PASS ${label} ${m.name}: the stealth actor flashed and faded back as the server's did`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

// [Kaori-Chani] Legacy, and the snapshot netcode at levels 2 and 3, where what a client draws is a mirror.
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netstealthflash", wad: buildNetStealthFlashPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
