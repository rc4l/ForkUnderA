// [Kaori-Chani] Actors of a class with a fua_Material that a server's scripts change, hosted with a player and an observer: exit 0 when each client holds every actor's material and own uniform values as the server does, its mirror's under the snapshot netcode.
//
// usage:  node scenarios/netactorprops.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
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
// [Kaori-Chani] SetActorProperty(tid, property, value), its APROP_ numbers as p_acs.h has them.
const APROP = { Alpha: 3, Gravity: 15, StencilColor: 41 };
const setProperty = (tid, prop, value) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, prop, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];
export const STENCIL = 0xff8000, GRAVITY = 0.25, ALPHA = 0.3;
// [Kaori-Chani] Actor 3's alpha, its only change: a set of a second-byte field alone, which a capture reading the first flags byte never told.
export const ALONE_ALPHA = 0.6;
// [Kaori-Chani] Actor 1's roll, SetActorRoll's 8192, the sprite orientation legacy's SetThingSpriteOrientation sends.
export const ROLL = 45;

// [Kaori-Chani] Script 1 gives actor 1 a tint of its own and a roll, takes actor 2's material away and sets its stencil colour,
// gravity and an alpha off the render word's 63rds, gives actor 3 such an alpha alone, and spawns actor 4 to take its material away in the same tic,
// before any capture has seen it; script 2 moves actor 1 to zxred and back in one tic, which lets its own values go on
// the same material.
export const SCRIPTS = [
  { open: false, number: 1, code: [...drop(callFunc(F.uniform3f, [1, s("tint"), 0, 65536, 0])),
    ...drop(callFunc(ACSF.SetActorRoll, [1, ROLL * 65536 / 360])), ...material(2, "none"),
    ...setProperty(2, APROP.StencilColor, STENCIL), ...setProperty(2, APROP.Gravity, GRAVITY * 65536),
    ...setProperty(2, APROP.Alpha, Math.round(ALPHA * 65536)), ...setProperty(3, APROP.Alpha, Math.round(ALONE_ALPHA * 65536)),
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

// [Kaori-Chani] What each actor holds after each script: its material's name and own uniform mask, absent for none,
// and its stencil colour, gravity, alpha and roll, absent for the class's 0, 1, 1 and 0.
const ACTOR2 = { fill: STENCIL, grav: GRAVITY, alpha: ALPHA };
const ACTOR3 = { mat: "zxglow", alpha: ALONE_ALPHA };
export const PHASES = [
  { name: "set", script: 1, want: [{ mat: "zxglow", uni: 1, roll: ROLL }, ACTOR2, ACTOR3, {}] },
  { name: "dropped", script: 2, want: [{ mat: "zxglow", roll: ROLL }, ACTOR2, ACTOR3, {}] },
];

// [Kaori-Chani] What is wrong with one instance's actors against `want`; with `mirror`, a snapshot client's, the
// mirror it draws each with is the one held, and must be there. Without `exactAlpha` an alpha is held to the render
// word's 63rds: below level 3 the exact value goes to the hidden legacy copy, and the props tell it only at level 3.
export function judgeProps(actors, want, { mirror = false, exactAlpha = true } = {}) {
  const faults = [];
  ACTORS.forEach((a, i) => {
    const r = (actors || []).find((row) => row.c === "ZXPropsGlow" && Math.abs(row.x - a.x) < 1 && (!mirror || row.mirror === 1));
    if (!r) { faults.push(`holds no ${mirror ? "mirror of " : ""}actor ${a.tid}`); return; }
    const w = want[i];
    if (r.mat !== w.mat) faults.push(`actor ${a.tid}: material ${r.mat ?? "none"}, not ${w.mat ?? "none"}`);
    if ((r.uni ?? 0) !== (w.uni ?? 0)) faults.push(`actor ${a.tid}: own uniforms ${r.uni ?? 0}, not ${w.uni ?? 0}`);
    if ((r.fill ?? 0) !== (w.fill ?? 0)) faults.push(`actor ${a.tid}: stencil ${hex(r.fill)}, not ${hex(w.fill)}`);
    if (Math.abs((r.grav ?? 1) - (w.grav ?? 1)) > 0.001) faults.push(`actor ${a.tid}: gravity ${r.grav ?? 1}, not ${w.grav ?? 1}`);
    const alpha = exactAlpha ? (w.alpha ?? 1) : sixtyThirds(w.alpha ?? 1);
    if (Math.abs((r.alpha ?? 1) - alpha) > 0.0005) faults.push(`actor ${a.tid}: alpha ${r.alpha ?? 1}, not ${alpha.toFixed(3)}`);
    if (Math.abs((r.roll ?? 0) - (w.roll ?? 0)) > 0.01) faults.push(`actor ${a.tid}: roll ${r.roll ?? 0}, not ${w.roll ?? 0}`);
  });
  return faults;
}
const hex = (v) => `0x${(v ?? 0).toString(16)}`;
// [Kaori-Chani] An alpha as the render word holds it, QuantAlpha's 63rds.
export const sixtyThirds = (a) => Math.round(Math.min(1, Math.max(0, a)) * 63) / 63;

// [Kaori-Chani] Long enough for a change to reach every client, its props event's resends included.
export const SETTLE_TICS = 70;
// [Kaori-Chani] And a member still wrong is read again every RETRY_TICS up to MORE_TICS more: a set waits on the client
// acking its entity's enter, which a client running its tics in bursts can take past the settle.
export const RETRY_TICS = 35, MORE_TICS = 210;

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

export async function judgeNetplay(set, label = "MAP01", { config = {} } = {}, deps = {}) {
  const { rows = actorsOf } = deps;
  // [Kaori-Chani] The snapshot is on unless a config turns it off, as the engine's own default is: a config with no cvars is not legacy.
  const cvars = config.serverCvars || {};
  const mirror = cvars.fua_snap !== 0;
  const exactAlpha = !mirror || (cvars.fua_snap_nolegacy ?? 2) >= 3;
  const sc = set.server.c;
  const members = [{ name: "server", c: sc, extra: {}, mirror: false, exactAlpha: true },
    ...set.clients.map((c) => ({ name: `${c.role} player ${c.player}`, c: c.c, extra: mirror ? { mirrors: 1 } : {}, mirror, exactAlpha }))];
  const faults = new Map(members.map((m) => [m.name, []]));
  for (const p of PHASES) {
    await cap.exec(sc, `puke ${p.script}`);
    await cap.waitTics(sc, SETTLE_TICS);
    const judged = async (m) => judgeProps(await rows(m.c, m.extra), p.want, { mirror: m.mirror, exactAlpha: m.exactAlpha });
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
    return f.length ? `FAIL ${label} ${m.name}: ${f.join("; ")}` : `PASS ${label} ${m.name}: each actor holds the server's material, own uniforms, stencil, gravity, alpha and roll`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [Kaori-Chani] Legacy, and the snapshot netcode at levels 2 and 3, where what a client draws is a mirror.
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netactorprops", wad: buildNetActorPropsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
