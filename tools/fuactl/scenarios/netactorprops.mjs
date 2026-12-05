// [Kaori-Chani] Actors of a class with a fua_Material that a server's scripts change, hosted with a player and an observer: exit 0 when each client holds every actor's material and own uniform values as the server does, its mirror's under the snapshot netcode.
//
// usage:  node scenarios/netactorprops.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { GLDEFS, SHADERS } from "./hwactormaterials.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "BROWN1" };
const GLOW = 20141;
const SPOT = 10;

// [Kaori-Chani] Four of one class that starts on zxglow, whose first uniform is tint, told apart by x; the map holds the
// first three and script 1 spawns the fourth at the spot.
export const ACTORS = [{ tid: 1, x: 256 }, { tid: 2, x: 512 }, { tid: 3, x: 768 }, { tid: 4, x: 896, spawned: true }];

export const DECORATE = `Actor ZXPropsGlow ${GLOW}
{
  Radius 16
  Height 56
  +NOGRAVITY
  +NOINTERACTION
  fua_Material "zxglow"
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
  for (const a of ACTORS.filter((a) => !a.spawned)) m.thing({ x: a.x, y: 320, angle: 270, type: GLOW, id: a.tid });
  m.thing({ x: 896, y: 320, angle: 270, type: THING.MapSpot, id: SPOT });
  for (const [type, x] of [[1, 384], [2, 512], [3, 640]]) m.thing({ x, y: 64, angle: 90, type });
  return m;
}

// [Kaori-Chani] The ACS functions by number, as fua.acs declares them.
const F = { material: 24006, uniform3f: 24009 };
export const STRINGS = ["zxglow", "zxred", "none", "tint", "ZXPropsGlow"];
const s = (name) => STRINGS.indexOf(name);
const drop = (words) => [...words, PCD.DROP];
const material = (tid, name) => drop(callFunc(F.material, [tid, s(name)]));

// [Kaori-Chani] Script 1 gives actor 1 a tint of its own, takes actor 2's material away, and spawns actor 4 to take its
// material away in the same tic, before any capture has seen it; script 2 moves actor 1 to zxred and back in one tic,
// which lets its own values go on the same material.
export const SCRIPTS = [
  { open: false, number: 1, code: [...drop(callFunc(F.uniform3f, [1, s("tint"), 0, 65536, 0])), ...material(2, "none"),
    ...drop(callFunc(ACSF.SpawnSpotForced, [s("ZXPropsGlow"), SPOT, 4, 0])), ...material(4, "none"), PCD.TERMINATE] },
  { open: false, number: 2, code: [...material(1, "zxred"), ...material(1, "zxglow"), PCD.TERMINATE] },
];

export function buildNetActorPropsPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
    ...Object.entries(SHADERS).map(([name, src]) => ({ name: `shaders/${name}.fp`, data: src })),
    { name: "mapinfo.txt", data: `map MAP01 "Props room"\n{\n}\n` },
  ]);
}

// [Kaori-Chani] What each actor holds after each script: its material's name and own uniform mask, absent for none.
export const PHASES = [
  { name: "set", script: 1, want: [{ mat: "zxglow", uni: 1 }, {}, { mat: "zxglow" }, {}] },
  { name: "dropped", script: 2, want: [{ mat: "zxglow" }, {}, { mat: "zxglow" }, {}] },
];

// [Kaori-Chani] What is wrong with one instance's actors against `want`; with `mirror`, a snapshot client's, the
// mirror it draws each with is the one held, and must be there.
export function judgeProps(actors, want, { mirror = false } = {}) {
  const faults = [];
  ACTORS.forEach((a, i) => {
    const r = (actors || []).find((row) => row.c === "ZXPropsGlow" && Math.abs(row.x - a.x) < 1 && (!mirror || row.mirror === 1));
    if (!r) { faults.push(`holds no ${mirror ? "mirror of " : ""}actor ${a.tid}`); return; }
    const w = want[i];
    if (r.mat !== w.mat) faults.push(`actor ${a.tid}: material ${r.mat ?? "none"}, not ${w.mat ?? "none"}`);
    if ((r.uni ?? 0) !== (w.uni ?? 0)) faults.push(`actor ${a.tid}: own uniforms ${r.uni ?? 0}, not ${w.uni ?? 0}`);
  });
  return faults;
}

// [Kaori-Chani] Long enough for a change to reach every client, its props event's resends included.
export const SETTLE_TICS = 70;
// [Kaori-Chani] And a member still wrong is read again every RETRY_TICS up to MORE_TICS more: a set waits on the client
// acking its entity's enter, which a client running its tics in bursts can take past the settle.
export const RETRY_TICS = 35, MORE_TICS = 210;

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

export async function judgeNetplay(set, label = "MAP01", { config = {} } = {}, deps = {}) {
  const { rows = actorsOf } = deps;
  const mirror = !!(config.serverCvars && config.serverCvars.fua_snap);
  const sc = set.server.c;
  const members = [{ name: "server", c: sc, extra: {}, mirror: false },
    ...set.clients.map((c) => ({ name: `${c.role} player ${c.player}`, c: c.c, extra: mirror ? { mirrors: 1 } : {}, mirror }))];
  const faults = new Map(members.map((m) => [m.name, []]));
  for (const p of PHASES) {
    await cap.exec(sc, `puke ${p.script}`);
    await cap.waitTics(sc, SETTLE_TICS);
    const judged = async (m) => judgeProps(await rows(m.c, m.extra), p.want, { mirror: m.mirror });
    const found = new Map();
    for (const m of members) found.set(m, await judged(m));
    for (let more = 0; more < MORE_TICS && [...found.values()].some((f) => f.length); more += RETRY_TICS) {
      await cap.waitTics(sc, RETRY_TICS);
      for (const m of members) if (found.get(m).length) found.set(m, await judged(m));
    }
    for (const m of members) faults.get(m.name).push(...found.get(m).map((f) => `${p.name}: ${f}`));
  }
  const lines = members.map((m) => {
    const f = faults.get(m.name);
    return f.length ? `FAIL ${label} ${m.name}: ${f.join("; ")}` : `PASS ${label} ${m.name}: each actor holds the server's material and own uniforms`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [Kaori-Chani] Legacy, and the snapshot netcode at levels 2 and 3, where what a client draws is a mirror.
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netactorprops", wad: buildNetActorPropsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
