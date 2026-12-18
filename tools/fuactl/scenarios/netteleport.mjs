// [Kaori-Chani] A player moved 24 units by SetActorPosition and back by Teleport_NoFog, again
// every second: exit 0 when the observer, read each tic, draws the player at one spot or the
// other and at both, as at level 3 a mirror glided across a move under the smoothing's snap
// distance that the server made in a tic, a legacy client the control.
//
// usage:  node scenarios/netteleport.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] The player's start, where the map spot it teleports back to stands.
export const START_X = 256, START_Y = 256, SPOT_TID = 1;
// [Kaori-Chani] The move, under the smoothing's 32 units a tic, and the tics between moves.
export const STEP = 24, HOLD = 35;
// [Kaori-Chani] How far a drawn x may stand from a spot, and the tics read, four moves.
export const TOLERANCE = 1, READ_TICS = 4 * HOLD + 10;
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };

// [Kaori-Chani] ENTER: wait, SetActorPosition(0, x + STEP, y, z, 0), wait, then Teleport_NoFog
// back to the map spot, and again.
export function moveScript() {
  const s = new AcsScript();
  s.label("loop").emit(PCD.DELAYDIRECT, HOLD,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETACTORX, PCD.PUSHNUMBER, STEP * 65536, PCD.ADD,
    PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.PUSHNUMBER, 0, PCD.GETACTORZ, PCD.PUSHNUMBER, 0,
    PCD.SETACTORPOSITION, PCD.DROP, PCD.DELAYDIRECT, HOLD,
    ...callSpecial(SPECIAL.Teleport_NoFog, [SPOT_TID, 0, 0, 0]));
  s.jump(PCD.GOTO, "loop");
  return s.words(0);
}

export function buildTeleportMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START_X, y: START_Y, angle: 0, type: 1 });
  m.thing({ x: START_X, y: START_Y, angle: 0, type: THING.MapSpot, id: SPOT_TID });
  addPlayerStarts(m, [[START_X, 64]]);
  return m;
}

export function buildTeleportPk3() {
  const behavior = acsScripts([{ code: moveScript(), type: SCRIPT.ENTER, number: 1 }], []);
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", buildTeleportMap(), { behavior })) }]);
}

// [Kaori-Chani] The moved player's row in one read, a mirror's where the snapshot draws one.
export function moverIn(rows, player) {
  const mine = (rows || []).filter((r) => r.player === player);
  return mine.find((r) => r.mirror) || mine[0] || null;
}

// [Kaori-Chani] The x values the server's reads held the player at, to a hundredth, in order.
export function spotsOf(reads, player) {
  const spots = [];
  for (const rows of reads) {
    const r = moverIn(rows, player);
    const x = r ? Math.round(r.x * 100) / 100 : null;
    if ((x !== null) && !spots.includes(x)) spots.push(x);
  }
  return spots.sort((a, b) => a - b);
}

// [Kaori-Chani] What is wrong with the server's moves: two spots STEP apart, the start one of them.
export function serverFaults(spots) {
  if ((spots.length === 2) && (spots[0] === START_X) && (spots[1] === START_X + STEP)) return [];
  return [`the player stood at ${spots.join(", ") || "nowhere"}, not ${START_X} and `
    + `${START_X + STEP}, so the fixture is invalid`];
}

// [Kaori-Chani] What is wrong with one machine's drawn player: a read between the spots, or a spot
// it never drew.
export function drawnFaults(reads, player, spots) {
  const faults = [];
  const between = [];
  const seen = new Set();
  for (const rows of reads) {
    const r = moverIn(rows, player);
    if (!r) continue;
    const at = spots.find((x) => Math.abs(r.x - x) <= TOLERANCE);
    if (at === undefined) between.push(r.x);
    else seen.add(at);
  }
  if (between.length) {
    faults.push(`drew the player between its spots in ${between.length} reads, at `
      + between.slice(0, 4).map((x) => x.toFixed(1)).join(", "));
  }
  for (const x of spots.filter((s) => !seen.has(s))) faults.push(`never drew the player at ${x}`);
  return faults;
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000, players: true, mirrors: true });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push(reply.actors || []);
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

export async function judgeNetplay(set, label) {
  const mover = set.clients.find((c) => c.role === "player");
  const observers = set.clients.filter((c) => c.role === "observer");
  await cap.waitTics(set.server.c, HOLD);
  const members = [set.server, ...observers];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const spots = spotsOf(reads[0], mover.player);
  const faults = serverFaults(spots).map((f) => `${who(set.server)}: ${f}`);
  if (!faults.length) {
    observers.forEach((m, i) => faults.push(...drawnFaults(reads[i + 1], mover.player, spots)
      .map((f) => `${who(m)}: ${f}`)));
  }
  return result(label, faults, `the observer drew the player at ${START_X} or `
    + `${START_X + STEP}, never between, and at both`);
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netteleport", wad: buildTeleportPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
