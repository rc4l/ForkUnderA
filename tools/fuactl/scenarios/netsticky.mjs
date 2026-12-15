// [MGOOOOOO] A server's sticky missiles (features/sticky) on a walker, on the player's own body as they walk, on a walker before a client joins, on a host the server kills, let go by A_fua_Unstick, on a lift's riser the server raises, and each client's own rider on a fast walker, hosted with a player and an observer on the legacy and snapshot netcodes and at 100 ms: exit 0 when every client's copy keeps the server's offset from its own copy of the host, rests where the server's does, and shows its state.
//
// usage:  node scenarios/netsticky.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { drawnRows } from "./netburrow.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SPOT_TID = 10;
const ACTOR_TID = 100;
const LIFT_TAG = 7;
const isDrill = (a) => /^ZXNetStick/.test(a.c);
// [Doruk-Aksoy] MAP07's clientside script, the tid it gives each client's rider, and the height it rides over the walker.
const RIDER_SCRIPT = 2;
const RIDER_TID = 200;
export const RIDER_HEIGHT = 40;
const FUA_STICK_OFFSET = 1;
const FUA_STICK = 24100;
const APROP_STICKHOSTALPHA = 61;
// [Kaori-Chani] The StickHostAlpha MAP02's script gives the drill in the player's body.
export const VIEW_ALPHA = 0.25;

// [MGOOOOOO] Each map: the actors puke 1 spawns at spots SPOT_TID.. with tids from ACTOR_TID (class, x, y, z), ACS run after them, the host each drill is judged against (a class, or the first player), and whether a client joins once the drill stuck or the player walks.
export const MAPS = {
  MAP01: { title: "On a walker", spawn: [["ZXNetStick", 100, 256, 24], ["ZXNetWalker", 300, 256, 0]], host: "ZXNetWalker" },
  // [MGOOOOOO] Fired into the first player's start from behind; the player then walks, so each client places it from its own copy of the body, the player's client from its prediction.
  MAP02: { title: "On the player", spawn: [["ZXNetStick", 16, 64, 24]], host: "player", walks: true, viewAlpha: true,
    // [Kaori-Chani] Once it has stuck, the server's script sets its StickHostAlpha, which only the player's own view draws.
    after: [PCD.DELAYDIRECT, 20, PCD.PUSHNUMBER, ACTOR_TID, PCD.PUSHNUMBER, APROP_STICKHOSTALPHA, PCD.PUSHNUMBER, VIEW_ALPHA * 65536, PCD.SETACTORPROPERTY] },
  MAP03: { title: "Joined while stuck", spawn: [["ZXNetStick", 100, 256, 24], ["ZXNetWalker", 300, 256, 0]], host: "ZXNetWalker", lateJoin: true },
  // [MGOOOOOO] The server kills the host 40 tics in: every copy goes to Stick.Lost (BAL2).
  MAP04: { title: "Host killed", spawn: [["ZXNetStick", 100, 256, 24], ["ZXNetStill", 300, 256, 0]],
    after: [PCD.DELAYDIRECT, 40, ...callSpecial(SPECIAL.Thing_Damage, [ACTOR_TID + 1, 200000, 0])] },
  // [MGOOOOOO] Let go 20 tics after sticking, it rests where the server's let go, in its released frame (BAL1 C).
  MAP05: { title: "Let go", spawn: [["ZXNetStickRelease", 100, 256, 24], ["ZXNetWalker", 300, 256, 0]] },
  // [MGOOOOOO] On a lift's riser 40 tics in, the lift raised 32: every copy rides its own lift to z 56.
  MAP06: { title: "On a lift", spawn: [["ZXNetStick", 500, 256, 24]], lift: true,
    after: [PCD.DELAYDIRECT, 40, ...callSpecial(SPECIAL.Floor_RaiseByValue, [LIFT_TAG, 64, 32])] },
  // [Doruk-Aksoy] Each client sticks its own client-side rider 40 over a fast walker by script 2, which the server starts on them all: it is drawn on the walker as drawn.
  MAP07: { title: "A client's own on a walker", spawn: [["ZXNetRunner", 300, 256, 0]], clientRider: true,
    after: callSpecial(SPECIAL.ACS_ExecuteAlways, [RIDER_SCRIPT, 0, 0, 0, 0]) },
};

// [MGOOOOOO] One room, a lift standing 64 high at x 600-700 on MAP06, and player starts in the west.
export function buildMap(map) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
  if (MAPS[map].lift) m.block(600, 192, 700, 320, { ...ROOM, heightfloor: 64, id: LIFT_TAG }, room, () => ({ texturebottom: "STEP1" }));
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  for (const [type, y] of [[1, 64], [2, 448], [3, 384]]) m.thing({ x: 64, y, angle: 0, type });
  return m;
}

export const DECORATE = `
Actor ZXNetStick
{
  Projectile
  Radius 4
  Height 8
  Damage 1
  +STICKY
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(16, 0, 0, CVF_REPLACE)
    Stop
  Stick:
    BAL1 B -1
    Stop
  Stick.Lost:
    BAL2 A -1
    Stop
  Death:
    BAL1 E -1
    Stop
  }
}

Actor ZXNetStickRelease : ZXNetStick
{
  States
  {
  Stick:
    BAL1 B 20
    BAL1 C -1 A_fua_Unstick
    Stop
  }
}

Actor ZXNetWalker
{
  Radius 16
  Height 56
  Health 100000
  +SOLID
  +SHOOTABLE
  +NOGRAVITY
  States
  {
  Spawn:
    TROO A 1 A_ChangeVelocity(2, 0, 0, CVF_REPLACE)
    Loop
  Death:
    TROO N -1
    Stop
  }
}

Actor ZXNetStill : ZXNetWalker
{
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ZXNetRunner : ZXNetWalker
{
  States
  {
  Spawn:
    TROO A 1 A_ChangeVelocity(4, 0, 0, CVF_REPLACE)
    Loop
  }
}

Actor ZXNetRider
{
  Radius 4
  Height 8
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}
`;

// [MGOOOOOO] Script 1, puked on the server, spawns the map's actors facing east, then runs its after code.
export function behavior(map) {
  const { spawn, after = [], clientRider } = MAPS[map];
  const code = spawn.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [i, SPOT_TID + i, ACTOR_TID + i, 0]), PCD.DROP]);
  const scripts = [{ code: [...code, ...after, PCD.TERMINATE], open: false, number: 1 }];
  if (clientRider) scripts.push({ code: riderScript(spawn.length), open: false, number: RIDER_SCRIPT, flags: SCRIPTF.CLIENTSIDE });
  return acsScripts(scripts, [...spawn.map(([cls]) => cls), ...(clientRider ? ["ZXNetRider"] : [])], { enhanced: true });
}

// [Doruk-Aksoy] MAP07's script 2 on each client: once the walker has reached it, a rider at the walker stuck RIDER_HEIGHT over it by fua_Stick.
function riderScript(riderString) {
  const handle = (tid) => callFunc(ACSF.fua_GetActorHandle, [tid]);
  return [PCD.DELAYDIRECT, 10, ...callFunc(ACSF.SpawnSpotForced, [riderString, ACTOR_TID, RIDER_TID, 0]), PCD.DROP,
    ...callFunc(FUA_STICK, [handle(RIDER_TID), handle(ACTOR_TID), FUA_STICK_OFFSET, 0, 0, RIDER_HEIGHT * 65536]), PCD.DROP, PCD.TERMINATE];
}

export function buildNetStickyPk3() {
  const maps = Object.keys(MAPS);
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
  ]);
}

// [MGOOOOOO] How far a copy's offset from its own host may differ from the server's: a rounding, as both place it from a host by the same offset.
export const OFFSET_UNITS = 1;
// [MGOOOOOO] How far a resting copy may sit from the server's.
export const REST_UNITS = 2;
// [MGOOOOOO] How far a copy on a moving host may sit from the server's, as the hosts' copies differ by up to a few tics of a 2-a-tic walk.
export const HOST_UNITS = 24;

// [MGOOOOOO] The host a drill is judged against on one machine: the map's host class, or the first player's body.
const hostIn = (actors, map) => (MAPS[map].host === "player" ? actors.find((a) => a.player === 0) : actors.find((a) => a.c === MAPS[map].host));

// [MGOOOOOO] What is wrong with one machine's drill against the server's: missing, its offset from its own host not the server's, elsewhere, or in another frame.
export function judgeCopy(map, server, client) {
  const s = server.find(isDrill), c = client.find(isDrill);
  if (!s) return ["the server holds no drill"];
  if (!c) return ["holds no drill"];
  const faults = [];
  const sh = MAPS[map].host ? hostIn(server, map) : null, ch = MAPS[map].host ? hostIn(client, map) : null;
  if (MAPS[map].host && (!sh || !ch)) return [`${sh ? "holds" : "the server holds"} no host`];
  if (sh) {
    const apart = Math.hypot(c.x - ch.x - (s.x - sh.x), c.y - ch.y - (s.y - sh.y), c.z - ch.z - (s.z - sh.z));
    if (apart > OFFSET_UNITS) faults.push(`its drill sits (${(c.x - ch.x).toFixed(1)}, ${(c.y - ch.y).toFixed(1)}, ${(c.z - ch.z).toFixed(1)}) from its host, ${apart.toFixed(1)} off the server's (${(s.x - sh.x).toFixed(1)}, ${(s.y - sh.y).toFixed(1)}, ${(s.z - sh.z).toFixed(1)})`);
  }
  const apart = Math.hypot(s.x - c.x, s.y - c.y, s.z - c.z);
  const units = sh ? HOST_UNITS : REST_UNITS;
  if (apart > units) faults.push(`its drill rests at (${c.x.toFixed(1)}, ${c.y.toFixed(1)}, ${c.z.toFixed(1)}), ${apart.toFixed(1)} from the server's`);
  if (s.sprite !== c.sprite) faults.push(`its drill shows ${c.sprite} where the server's shows ${s.sprite}`);
  return faults;
}

// [MGOOOOOO] The server's own outcome: stuck (B), lost (BAL2), let go (C), or on the lift at z 56.
export function judgeServer(map, actors) {
  // [Doruk-Aksoy] MAP07's riders are each client's own, so the server holds its walker and none.
  if (MAPS[map].clientRider) {
    if (actors.some((a) => a.c === "ZXNetRider")) return ["the server holds a client-side rider"];
    return actors.some((a) => a.c === "ZXNetRunner") ? [] : ["the server holds no walker"];
  }
  const drill = actors.find(isDrill);
  if (!drill) return ["the server holds no drill"];
  const want = map === "MAP04" ? "BAL2A" : map === "MAP05" ? "BAL1C" : "BAL1B";
  if (drill.sprite !== want) return [`the server's drill shows ${drill.sprite}, not ${want}`];
  if (MAPS[map].lift && Math.abs(drill.z - 56) > 0.01) return [`the server's drill rests at z ${drill.z.toFixed(2)}, not 56 on the raised lift`];
  return [];
}

const actorsOf = async (c) => (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];
// [Doruk-Aksoy] A client's actors with its client-side ones, as drawn when it draws mirrors.
const ownDrawnOf = async (c, mirrors) => drawnRows((await c.rpc("world.actors", { limit: 100000, all: 1, mirrors: mirrors ? 1 : 0 }))?.actors || [], mirrors);

// [Doruk-Aksoy] What is wrong with one client's own rider: missing, or not RIDER_HEIGHT over the walker as that client draws it.
export function judgeRider(drawn) {
  const rider = drawn.find((a) => a.c === "ZXNetRider"), walker = drawn.find((a) => a.c === "ZXNetRunner");
  if (!rider || !walker) return [`holds no ${rider ? "walker" : "rider"}`];
  const apart = Math.hypot(rider.x - walker.x, rider.y - walker.y, rider.z - walker.z - RIDER_HEIGHT);
  return apart > OFFSET_UNITS ? [`its rider is drawn (${(rider.x - walker.x).toFixed(1)}, ${(rider.y - walker.y).toFixed(1)}, ${(rider.z - walker.z).toFixed(1)}) from the walker it draws, ${apart.toFixed(1)} off (0, 0, ${RIDER_HEIGHT})`] : [];
}
// [MGOOOOOO] A client's actors as it draws them: a snapshot mirror listed beside the hidden copy it stands for.
const drawnOf = async (c) => (await c.rpc("world.actors", { limit: 100000, mirrors: 1 }))?.actors || [];

// [MGOOOOOO] The player's own client mid-walk: the drill it draws (its mirror when it has one) at the server's offset from the body it predicts, not a ping behind it.
export function judgeWalking(map, server, drawn) {
  const sd = server.find(isDrill), sh = hostIn(server, map);
  const drills = drawn.filter(isDrill);
  const d = drills.find((a) => a.mirror) || drills[0];
  const body = drawn.find((a) => a.player === 0 && !a.mirror);
  if (!sd || !sh || !d || !body) return ["mid-walk the player's client held no drill or no body"];
  const apart = Math.hypot(d.x - body.x - (sd.x - sh.x), d.y - body.y - (sd.y - sh.y), d.z - body.z - (sd.z - sh.z));
  return apart > OFFSET_UNITS ? [`mid-walk the player's client drew its drill ${apart.toFixed(1)} off the server's offset from the body it predicts`] : [];
}

// [Kaori-Chani] Whether a config's clients draw mirrors: the snapshot is on unless a config turns it off, as the engine's own default is.
export const readsMirrors = (config) => (config.serverCvars || {}).fua_snap !== 0;

// [Kaori-Chani] What is wrong with each client's own view of the drill in the player's body: the player's client draws it at VIEW_ALPHA, any other at its alpha of 1.
export function judgeViewAlpha(clients, reads) {
  const faults = [];
  for (const [i, c] of clients.entries()) {
    const d = (reads[i] || []).find(isDrill);
    if (!d) { faults.push(`${c.role} player ${c.player} holds no drill`); continue; }
    const drawn = d.valpha ?? d.alpha;
    const want = c.role === "player" ? VIEW_ALPHA : 1;
    if (Math.abs(drawn - want) > 0.01) faults.push(`${c.role} player ${c.player}'s own view draws its drill at ${drawn}, not ${want}`);
  }
  return faults;
}

export async function judgeNetplay(set, label, { map, config = {} }) {
  const sc = set.server.c;
  const mirrors = readsMirrors(config);
  await cap.exec(sc, "puke 1");
  let joinedLate = "";
  if (MAPS[map].lateJoin) {
    await cap.waitTics(sc, 30);
    await addClient(set, { role: "player" });
    const drill = (await actorsOf(sc)).find(isDrill);
    if (!drill || drill.sprite !== "BAL1B") joinedLate = "the joiner arrived before the drill stuck";
  }
  let walking = null;
  if (MAPS[map].walks) {
    // [MGOOOOOO] The player walks once struck, read mid-walk as its own client draws it, then stands, so every copy is read at rest beside the server's.
    await cap.waitTics(sc, 30);
    const walker = set.clients.find((c) => c.role === "player").c;
    await cap.exec(walker, "+forward", { quietMs: 60 });
    await cap.waitTics(sc, 12);
    walking = await drawnOf(walker);
    await cap.waitTics(sc, 8);
    await cap.exec(walker, "-forward", { quietMs: 60 });
  }
  await cap.waitTics(sc, 90);
  const reads = [await actorsOf(sc), ...(await Promise.all(set.clients.map(async (c) => drawnRows(mirrors ? await drawnOf(c.c) : await actorsOf(c.c), mirrors))))];
  const lines = [];
  let failed = 0;
  const own = [...(joinedLate ? [joinedLate] : []), ...judgeServer(map, reads[0])];
  lines.push(own.length ? `FAIL ${label} server: ${own.join("; ")}` : `PASS ${label} server: stuck as offline`);
  if (own.length) failed++;
  if (walking) {
    const drawn = judgeWalking(map, reads[0], walking);
    lines.push(drawn.length ? `FAIL ${label} walking: ${drawn.join("; ")}` : `PASS ${label} walking: drawn on the body the player's client predicts`);
    if (drawn.length) failed++;
  }
  if (MAPS[map].clientRider) {
    for (const c of set.clients) {
      const faults = judgeRider(await ownDrawnOf(c.c, mirrors));
      const name = `${label} ${c.role} player ${c.player}`;
      lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: its own rider drawn on the walker it draws`);
      if (faults.length) failed++;
    }
    return { lines, failed };
  }
  for (const [i, c] of set.clients.entries()) {
    const faults = judgeCopy(map, reads[0], reads[i + 1]);
    const name = `${label} ${c.role} player ${c.player}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: on its own host at the server's offset`);
    if (faults.length) failed++;
  }
  // [Kaori-Chani] Under the snapshot the drawn mirror's view alpha reads the stick, which the hidden legacy copy holds at level 2 and the mirror itself at level 3.
  if (MAPS[map].viewAlpha && readsMirrors(config)) {
    const faults = judgeViewAlpha(set.clients, reads.slice(1));
    lines.push(faults.length ? `FAIL ${label} view alpha: ${faults.join("; ")}` : `PASS ${label} view alpha: the player's own view draws its drill at ${VIEW_ALPHA}, the observer's at 1`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

// [Kaori-Chani] Legacy, the snapshot at levels 2 and 3, where a client draws mirrors, and legacy at 100 ms of ping.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "ping100", players: 1, observers: 1, lag: "100,100", serverCvars: LEGACY_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsticky", wad: buildNetStickyPk3(), maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
