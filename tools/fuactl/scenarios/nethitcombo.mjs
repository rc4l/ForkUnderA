// [MGOOOOOO] Burrowing, sticky and polygon-hit projectiles together on a server (features/burrow, features/sticky, features/hitshape): a sticky drill struck beside its way out, a shootable mine on a burrowing carrier's nose, a dart on a monster the server morphs and unmorphs (by script and by its death, and one stuck at its spawn the tic the monster is morphed), a dart turning with an octagon, two shootable drills crossing in a wall, a dart kept on the player's corpse through a respawn, and a mine on the player's front their own bullet passes, hosted with a player and an observer on the legacy and snapshot netcodes and at 100 ms: exit 0 when the server's own outcome is right and every client's copy keeps the server's offset from its own copy of its host and rests where the server's does.
//
// usage:  node scenarios/nethitcombo.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { snapLevel, drawnRows } from "./netburrow.mjs";
import { pathAt, startFor } from "./hitcombo.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SEALED = { blockprojectiles: true };
const SPOT_TID = 10;
// [MGOOOOOO] The tid of a map's first spot that nothing is spawned at.
const EXTRA_SPOT_TID = 60;
const ACTOR_TID = 100;
const APROP_HITSIDES = 62;
const T = (n) => ACTOR_TID + n;
const ONE = 65536;
const fx = (v) => Math.round(v * ONE);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const FAR = 576;
const DEG = Math.PI / 180;
const velocity = (deg, speed) => `A_ChangeVelocity(${(speed * Math.cos(deg * DEG)).toFixed(4)}, ${(speed * Math.sin(deg * DEG)).toFixed(4)}, 0, CVF_REPLACE)`;
const walk = (tid, vx, vy) => [...callFunc(ACSF.SetActorVelocity, [tid, fx(vx), fx(vy), 0, 0, 0]), PCD.DROP];
// [MGOOOOOO] MorphActor's styles undoing a morph when the morphed body dies, and the original living on.
const MRF_UNDOBYDEATH = 0x200;
const MRF_UNDOBYDEATHSAVES = 0x800;

// [MGOOOOOO] A west room to 512 and an east room from 512 + thick to east, burrowed only through the wall between them.
function lane(m, thick = 64, east = 1088) {
  m.room(0, 0, 512, 512, ROOM, (edge) => ({ side: WALL, line: edge === "east" ? {} : SEALED }));
  m.room(512 + thick, 0, east, 512, ROOM, (edge) => ({ side: WALL, line: edge === "west" ? {} : SEALED }));
}
const room = (m) => m.room(0, 0, 1088, 512, ROOM, () => ({ side: WALL }));

// [MGOOOOOO] Each map: the actors puke 1 spawns at spots (class, x, y, height), ACS run after them, the player's and observer's starts, the stuck classes judged with the host each rides (a class, "player", "corpse", or none for geometry), the server's own outcome, and what the player's client does.
export const MAPS = {
  // [MGOOOOOO] A sticky drill heading 70 degrees comes out beside a box 18 south of its way out, and sticks to it in the open.
  MAP01: { title: "Struck beside the way out", build: lane, spawn: [["ZXNetBox", FAR + 16, 282, 0], ["ZXNetDrillSteep", ...pathAt(FAR, 300, 70, 500), 32]],
    starts: [[64, 448, 0], [64, 400, 0]], tracked: [["ZXNetDrillSteep", "ZXNetBox"]], server: (a) => stuckAt(a, "ZXNetDrillSteep", (d) => d.x >= FAR, "in the open past x 576") },
  // [MGOOOOOO] A shootable mine strikes a burrowing carrier's nose and rides it through the wall, the carrier never striking it, to the east room's near wall.
  // [MGOOOOOO] The mine thinks first and the carrier comes at 4, so the mine reaches the nose before the carrier's wider reach of the mine's HitRadius reaches it.
  MAP02: { title: "On a carrier's nose", build: (m) => lane(m, 64, 720), spawn: [["ZXNetMineHeadOn", 480, 256, 24], ["ZXNetCarrier", 300, 256, 20]],
    starts: [[64, 448, 0], [64, 400, 0]], tracked: [["ZXNetMineHeadOn", "ZXNetCarrier"]],
    server: (a) => [...stuckAt(a, "ZXNetMineHeadOn", (d) => d.x > 620, "through the wall"), ...healthOf(a, "ZXNetMineHeadOn", 10)] },
  // [MGOOOOOO] The server morphs the monster a dart is stuck to, then walks the morphed one north: the dart rides it, on every machine.
  MAP03: { title: "On a morphed monster", build: room, spawn: [["ZXNetMonster", 300, 256, 0], ["ZXNetDart", 100, 256, 24]], starts: [[64, 448, 0], [64, 400, 0]],
    after: [PCD.DELAYDIRECT, 30, ...morph(T(0)), PCD.DELAYDIRECT, 5, ...walk(T(0), 0, 4)], tracked: [["ZXNetDart", "ZXNetMorphed"]],
    server: (a) => onHostAt(a, "ZXNetDart", "ZXNetMorphed", (dx, dy) => Math.abs(dy) < 1 && dx < -19 && dx > -24) },
  // [MGOOOOOO] Morphed, then unmorphed and walked east: the dart rides the monster again.
  MAP04: { title: "On an unmorphed monster", build: room, spawn: [["ZXNetMonster", 300, 256, 0], ["ZXNetDart", 100, 256, 24]], starts: [[64, 448, 0], [64, 400, 0]],
    after: [PCD.DELAYDIRECT, 30, ...morph(T(0)), PCD.DELAYDIRECT, 30, ...push(T(0), 1), PCD.UNMORPHACTOR, PCD.DROP, PCD.DELAYDIRECT, 5, ...walk(T(0), 4, 0)],
    tracked: [["ZXNetDart", "ZXNetMonster"]], server: (a) => onHostAt(a, "ZXNetDart", "ZXNetMonster", (dx, dy) => Math.abs(dy) < 1 && dx < -19 && dx > -24) },
  // [MGOOOOOO] The server turns an octagon a +STICKFOLLOWANGLE dart is stuck to 90 degrees: the dart turns round to its south face.
  MAP05: { title: "Turned with an octagon", build: room, spawn: [["ZXNetOct", 300, 256, 0], ["ZXNetDartTurns", 100, 256, 24]], starts: [[64, 448, 0], [64, 400, 0]],
    after: [PCD.DELAYDIRECT, 30, ...push(T(0), ONE / 4), PCD.SETACTORANGLE], tracked: [["ZXNetDartTurns", "ZXNetOct"]],
    server: (a) => onHostAt(a, "ZXNetDartTurns", "ZXNetOct", (dx, dy) => Math.abs(dx) < 1 && dy < -19 && dy > -24) },
  // [MGOOOOOO] Two shootable sticky drills cross inside a 128 wall and stick to the far rooms' far walls.
  MAP06: { title: "Crossing in a wall", build: (m) => lane(m, 128), spawn: [["ZXNetDrillCrossEast", 496, 256, 24], ["ZXNetDrillCrossWest", 656, 256, 24]],
    starts: [[64, 448, 0], [64, 400, 0]], tracked: [["ZXNetDrillCrossEast", null], ["ZXNetDrillCrossWest", null]],
    server: (a) => [...stuckAt(a, "ZXNetDrillCrossEast", (d) => d.x > 1000, "on the east room's far wall"), ...stuckAt(a, "ZXNetDrillCrossWest", (d) => d.x < 100, "on the west room's far wall")] },
  // [MGOOOOOO] A +STICKPASTDEATH dart in the player's back; the player walks, dies and respawns at the start: the dart stays on the corpse.
  MAP07: { title: "Kept on the corpse", build: room, spawn: [["ZXNetDartPastDeath", 16, 256, 24]], starts: [[64, 256, 0], [64, 448, 0]], respawns: true,
    tracked: [["ZXNetDartPastDeath", "corpse"]], server: corpseKeepsIt },
  // [MGOOOOOO] A shootable mine stuck on the player's front; the player's own bullet passes it.
  MAP08: { title: "The player's own bullet", build: room, spawn: [["ZXNetTurret", 200, 256, 0]], starts: [[512, 256, 180], [64, 448, 0]], fires: true,
    tracked: [["ZXNetMinePlayer", "player"]], server: (a) => [...stuckAt(a, "ZXNetMinePlayer", () => true, "on the player"), ...healthOf(a, "ZXNetMinePlayer", 10)] },
  // [MGOOOOOO] Morphed by a morph its death undoes and survives, then killed and the original walked east: the dart rides the original again.
  MAP09: { title: "Unmorphed by death", build: room, spawn: [["ZXNetMonster", 300, 256, 0], ["ZXNetDart", 100, 256, 24]], starts: [[64, 448, 0], [64, 400, 0]],
    after: [PCD.DELAYDIRECT, 30, ...morph(T(0), MRF_UNDOBYDEATH | MRF_UNDOBYDEATHSAVES), PCD.DELAYDIRECT, 30, ...callSpecial(SPECIAL.Thing_Damage, [T(0), 100000, 0]),
      PCD.DELAYDIRECT, 5, ...walk(T(0), 4, 0)],
    tracked: [["ZXNetDart", "ZXNetMonster"]], server: (a) => onHostAt(a, "ZXNetDart", "ZXNetMonster", (dx, dy) => Math.abs(dy) < 1 && dx < -19 && dx > -24) },
  // [MGOOOOOO] The server's script fires a dart from a spot touching the monster, so it sticks at its spawn, and morphs the monster in the same tic: the stick's first send, not a quiet one, puts every copy in its Stick state on the morphed body.
  MAP10: { title: "Stuck at its spawn, then morphed", build: room, spawn: [["ZXNetMonster", 300, 256, 0]], spots: [[274, 256, 24]], strings: ["ZXNetDart"],
    starts: [[64, 448, 0], [64, 400, 0]], after: (strings) => [...push(EXTRA_SPOT_TID, strings.indexOf("ZXNetDart"), 0, 16 * 8, 0, 0, 0), PCD.SPAWNPROJECTILE, ...morph(T(0))],
    tracked: [["ZXNetDart", "ZXNetMorphed"]], stuckOnEvery: ["ZXNetDart"],
    server: (a) => onHostAt(a, "ZXNetDart", "ZXNetMorphed", (dx, dy) => Math.abs(dy) < 1 && dx < -10 && dx > -24) },
  // [MGOOOOOO] hitcombo's MAP11 played: the server makes a box an octagon, which its clients are not told, and a sticky drill passes the corner it trimmed (every client's copy too, as a probe of this map saw), burrows the east wall for 10 seconds and sticks past it, every copy digging with the server's.
  MAP11: { title: "Held, then burrowed", build: (m) => { m.room(0, 0, 1024, 1536, ROOM, () => ({ side: WALL })); m.room(1088, 0, 1600, 1536, ROOM, () => ({ side: WALL })); },
    spawn: [["ZXNetBox", 800, 200, 0], ["ZXNetStickyDrillSlow", ...startFor(800, 200, 45, 24, 150), 24]], starts: [[64, 448, 0], [64, 400, 0]],
    after: [...push(T(0), APROP_HITSIDES, 8), PCD.SETACTORPROPERTY], readMid: { at: 150, classes: ["ZXNetStickyDrillSlow"], units: 8 }, settle: 520,
    tracked: [["ZXNetStickyDrillSlow", null]], server: (a) => stuckAt(a, "ZXNetStickyDrillSlow", (d) => d.x > 1590, "on the east room's east wall") },
};

// [MGOOOOOO] ACS MorphActor turning tid into ZXNetMorphed in style, by the string table's indices.
function morph(tid, style = 0) {
  return [...push(tid, 0, 1, 0, style, 0, 0), PCD.MORPHACTOR, PCD.DROP];
}

// [MGOOOOOO] The script's strings: an empty class name, then the morph's monster class.
const MORPH_STRINGS = ["", "ZXNetMorphed"];

const one = (actors, cls) => actors.find((a) => a.c === cls);
const STUCK = "BAL1B";

// [MGOOOOOO] The server's own outcome: the class stuck (frame B) where where says.
function stuckAt(actors, cls, where, what) {
  const d = one(actors, cls);
  if (!d) return [`the server holds no ${cls}`];
  if (d.sprite !== STUCK) return [`the server's ${cls} shows ${d.sprite}, not stuck`];
  return where(d) ? [] : [`the server's ${cls} rests at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}), not ${what}`];
}

function healthOf(actors, cls, want) {
  const d = one(actors, cls);
  return d && d.health !== want ? [`the server's ${cls} has health ${d.health}, not ${want}`] : [];
}

// [MGOOOOOO] The server's stuck class on its host at an offset ok(dx, dy) says.
function onHostAt(actors, cls, hostCls, ok) {
  const d = one(actors, cls), h = one(actors, hostCls);
  if (!d || !h) return [`the server holds no ${d ? hostCls : cls}`];
  const dx = d.x - h.x, dy = d.y - h.y;
  return d.sprite === STUCK && ok(dx, dy) ? [] : [`the server's ${cls} shows ${d.sprite} at (${dx.toFixed(1)}, ${dy.toFixed(1)}) from its ${hostCls}`];
}

// [MGOOOOOO] The player's corpse, the body a respawn left, and the player's new body.
const corpseOf = (actors) => actors.find((a) => /Player$/.test(a.c) && a.player < 0 && a.health <= 0);
const bodyOf = (actors) => actors.find((a) => a.player === 0);

// [MGOOOOOO] The dart stays on the corpse the player left, the new body far from it.
function corpseKeepsIt(actors) {
  const d = one(actors, "ZXNetDartPastDeath"), corpse = corpseOf(actors), body = bodyOf(actors);
  if (!d || !corpse || !body) return [`the server holds no ${!d ? "dart" : !corpse ? "corpse" : "new body"}`];
  const faults = [];
  if (Math.hypot(body.x - corpse.x, body.y - corpse.y) < 64) faults.push(`the new body stands ${Math.hypot(body.x - corpse.x, body.y - corpse.y).toFixed(1)} from the corpse, too near to tell them apart`);
  if (Math.hypot(d.x - corpse.x, d.y - corpse.y) > 40) faults.push(`the dart rests at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}), not on the corpse at (${corpse.x.toFixed(1)}, ${corpse.y.toFixed(1)})`);
  return faults;
}

// [MGOOOOOO] The host a stuck class is judged against on one machine.
function hostIn(actors, host) {
  if (host === "player") return bodyOf(actors);
  if (host === "corpse") return corpseOf(actors);
  return host ? one(actors, host) : null;
}

// [MGOOOOOO] How far a copy's offset from its own host may differ from the server's, and how far a resting copy may sit from the server's.
export const OFFSET_UNITS = 1;
export const REST_UNITS = 2;

// [MGOOOOOO] What is wrong with one machine's copies against the server's: missing, off the server's offset from their own host, or resting elsewhere.
export function judgeCopies(map, server, client) {
  const faults = [];
  for (const [cls, host] of MAPS[map].tracked) {
    const s = one(server, cls), c = one(client, cls);
    if (!s) { faults.push(`the server holds no ${cls}`); continue; }
    if (!c) { faults.push(`holds no ${cls}`); continue; }
    const sh = hostIn(server, host), ch = hostIn(client, host);
    if (host && (!sh || !ch)) { faults.push(`${sh ? "holds" : "the server holds"} no ${host} for its ${cls}`); continue; }
    if (sh) {
      const apart = Math.hypot(c.x - ch.x - (s.x - sh.x), c.y - ch.y - (s.y - sh.y), c.z - ch.z - (s.z - sh.z));
      if (apart > OFFSET_UNITS) faults.push(`its ${cls} sits (${(c.x - ch.x).toFixed(1)}, ${(c.y - ch.y).toFixed(1)}) from its ${host}, ${apart.toFixed(1)} off the server's (${(s.x - sh.x).toFixed(1)}, ${(s.y - sh.y).toFixed(1)})`);
    }
    const apart = Math.hypot(s.x - c.x, s.y - c.y, s.z - c.z);
    if (apart > REST_UNITS) faults.push(`its ${cls} rests at (${c.x.toFixed(1)}, ${c.y.toFixed(1)}, ${c.z.toFixed(1)}), ${apart.toFixed(1)} from the server's`);
  }
  for (const cls of MAPS[map].stuckOnEvery || []) {
    const c = one(client, cls);
    if (c && c.sprite !== STUCK) faults.push(`its ${cls} shows ${c.sprite}, not its Stick state`);
  }
  return faults;
}

export function buildMap(map) {
  const m = new UdmfMap();
  MAPS[map].build(m);
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  (MAPS[map].spots || []).forEach(([x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: EXTRA_SPOT_TID + i }));
  MAPS[map].starts.forEach(([x, y, angle], i) => m.thing({ x, y, angle, type: i + 1 }));
  return m;
}

const PROJECTILE = "  Projectile\n  Radius 4\n  Height 8\n  Damage (1)";
const MINE = "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  +STICKY\n  Radius 6\n  Height 12\n  HitRadius 10\n  fua_HitSides 8\n  Health 10\n  Speed 16\n  Damage (1)";
const SHOOTABLE_DRILL = "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50\n  Radius 4\n  Height 8\n  Damage (5)\n  +STICKY\n  +CANBURROW\n  BurrowDistance 256";

// [MGOOOOOO] A projectile set off at vel on its spawn, frame B once stuck, BAL2 once its host is lost, frame E once exploded.
function flier(name, body, vel) {
  return `
Actor ${name}
{
${body}
  States
  {
  Spawn:
    BAL1 A -1${vel ? ` NoDelay ${vel}` : ""}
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
`;
}

export const DECORATE = [
  flier("ZXNetDrillSteep", `${PROJECTILE}\n  Damage (5)\n  +STICKY\n  +CANBURROW\n  BurrowDistance 256\n  BurrowExitTime 8`, velocity(70, 10)),
  flier("ZXNetStickyDrillSlow", `${PROJECTILE}\n  +STICKY\n  +CANBURROW\n  BurrowDistance 256\n  BurrowEnterTime 350`, velocity(45, 10)),
  flier("ZXNetMineHeadOn", MINE, velocity(180, 16)),
  flier("ZXNetCarrier", "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  +CANBURROW\n  Radius 8\n  Height 16\n  Health 100\n  Damage (1)\n  BurrowDistance 128", velocity(0, 4)),
  flier("ZXNetDart", `${PROJECTILE}\n  +STICKY`, velocity(0, 16)),
  flier("ZXNetDartTurns", `${PROJECTILE}\n  +STICKY\n  +STICKFOLLOWANGLE`, velocity(0, 16)),
  flier("ZXNetDartPastDeath", `${PROJECTILE}\n  +STICKY\n  +STICKPASTDEATH`, velocity(0, 16)),
  flier("ZXNetDrillCrossEast", SHOOTABLE_DRILL, velocity(0, 10)),
  flier("ZXNetDrillCrossWest", SHOOTABLE_DRILL, velocity(180, 10)),
  flier("ZXNetMinePlayer", MINE, null),
  `
Actor ZXNetBox
{
  Radius 16
  Height 56
  Health 100000
  Mass 100000
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  +DONTTHRUST
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ZXNetOct : ZXNetBox
{
  fua_HitSides 8
}

Actor ZXNetMonster : ZXNetBox
{
  Monster
  fua_HitSides 8
}

Actor ZXNetMorphed : MorphedMonster
{
  Radius 10
  Height 24
  Health 1000
  Mass 100000
  +NOBLOOD
  +DONTTHRUST
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ZXNetTurret
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 5
    TNT1 A 0 A_CustomMissile("ZXNetMinePlayer", 32, 0, 0, CMF_AIMDIRECTION)
    TNT1 A -1
    Stop
  }
}

Actor ZXNetFireBullet : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_FireBullets(0, 0, 1, 20, "BulletPuff", FBF_NORANDOM)
    Stop
  }
}
`,
].join("");

// [MGOOOOOO] Script 1, puked on the server, spawns the map's actors facing east with tids from ACTOR_TID, then runs its after code (or the code after(strings) gives).
export function behavior(map) {
  const { spawn, after = [], strings: extra = [] } = MAPS[map];
  const strings = [...MORPH_STRINGS, ...spawn.map(([cls]) => cls), ...extra];
  const code = spawn.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [MORPH_STRINGS.length + i, SPOT_TID + i, T(i), 0]), PCD.DROP]);
  const tail = typeof after === "function" ? after(strings) : after;
  return acsScripts([{ code: [...code, ...tail, PCD.TERMINATE], open: false, number: 1 }], strings, { enhanced: true });
}

export function buildNetHitComboPk3() {
  const maps = Object.keys(MAPS);
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
  ]);
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

// [MGOOOOOO] What is wrong with each client's copies of classes read mid-way: more than units from the server's.
export function judgeMidway(server, clients, reads, { classes, units }) {
  const faults = [];
  for (const [i, c] of clients.entries()) for (const cls of classes) {
    const s = one(server, cls), d = one(reads[i], cls);
    if (!s || !d) { faults.push(`${c.role} player ${c.player} or the server holds no ${cls} mid-way`); continue; }
    const apart = Math.hypot(s.x - d.x, s.y - d.y, s.z - d.z);
    if (apart > units) faults.push(`mid-way ${c.role} player ${c.player}'s ${cls} was at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}), ${apart.toFixed(1)} from the server's at (${s.x.toFixed(1)}, ${s.y.toFixed(1)})`);
  }
  return faults;
}

// [MGOOOOOO] The server's script, then the player's part: walking off, dying and respawning, or firing at the turret's mine on them; a map's mid-way read, then every machine read once all rests, a client as it draws.
export async function judgeNetplay(set, label, { map, config = {} }) {
  const sc = set.server.c;
  const player = set.clients.find((c) => c.role === "player").c;
  const exec = (c, text) => cap.exec(c, text, { quietMs: 120 });
  const mirrors = snapLevel(config) > 0;
  const drawnOf = async (c) => drawnRows(await actorsOf(c, mirrors ? { mirrors: 1 } : {}), mirrors);
  const { readMid, settle = 120 } = MAPS[map];
  await cap.exec(sc, "puke 1");
  const midway = [];
  if (readMid) {
    await cap.waitTics(sc, readMid.at);
    const [server, ...reads] = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
    midway.push(...judgeMidway(server, set.clients, reads, readMid));
  }
  if (MAPS[map].respawns) {
    // [MGOOOOOO] Struck from behind, the player walks east 15 tics, dies there, and respawns at the start.
    await cap.waitTics(sc, 20);
    await exec(player, "+forward");
    await cap.waitTics(sc, 15);
    await exec(player, "-forward");
    await cap.waitTics(sc, 10);
    await exec(player, "kill");
    await cap.waitTics(sc, 40);
    await exec(player, "+use");
    await cap.waitTics(sc, 5);
    await exec(player, "-use");
  }
  if (MAPS[map].fires) {
    await cap.waitTics(sc, 45);
    await exec(player, "give ZXNetFireBullet");
  }
  await cap.waitTics(sc, settle - (readMid ? readMid.at : 0));
  const reads = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
  const lines = [];
  let failed = 0;
  if (readMid) {
    lines.push(midway.length ? `FAIL ${label} mid-way: ${midway.join("; ")}` : `PASS ${label} mid-way: every copy where the server's is`);
    if (midway.length) failed++;
  }
  const own = MAPS[map].server(reads[0]);
  lines.push(own.length ? `FAIL ${label} server: ${own.join("; ")}` : `PASS ${label} server: as offline`);
  if (own.length) failed++;
  for (const [i, c] of set.clients.entries()) {
    const faults = judgeCopies(map, reads[0], reads[i + 1]);
    const name = `${label} ${c.role} player ${c.player}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: every copy on its own host at the server's offset`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

// [MGOOOOOO] Legacy, the snapshot at levels 2 and 3, where a client draws mirrors, and legacy at 100 ms of ping.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "ping100", players: 1, observers: 1, lag: "100,100", serverCvars: LEGACY_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nethitcombo", wad: buildNetHitComboPk3(), maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
