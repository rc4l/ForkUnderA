// [MGOOOOOO] Rippers (features/ripper) with burrowing, sticky and polygon-hit projectiles (features/burrow, features/sticky, features/hitshape): ripping in flight, inside a wall's gaps and coming out spent, sticky rippers kept to one bite or spent on walkers and carried off, rippers past an octagon's corner, a ripper drill down through a floor, one a client joins while it digs, the player's own ripper through the mine on their body, and a ripper drill crossing a shootable one in a wall, played offline (again through a savegame made mid-way, which must change nothing) and hosted with a player and an observer on the legacy and snapshot netcodes and at 100 ms: exit 0 when the outcome on its own machine is what the rules say and every client's copy rests where the server's does, with its health, frame and alpha.
//
// usage:  node scenarios/ripcombo.mjs [port] [--map MAPxx] [--config name]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, holdWaitMs, MUTE } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { snapLevel, drawnRows } from "./netburrow.mjs";
import { startFor } from "./hitcombo.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SEALED = { blockprojectiles: true };
const SPOT_TID = 10;
// [MGOOOOOO] The tid of the first spot a map's later spawns use.
const LATER_SPOT_TID = 60;
const ACTOR_TID = 100;
const T = (n) => ACTOR_TID + n;
const ONE = 65536;
const fx = (v) => Math.round(v * ONE);
const DEG = Math.PI / 180;
const FAR = 576;
const walk = (tid, vx, vy) => [...callFunc(ACSF.SetActorVelocity, [tid, fx(vx), fx(vy), 0, 0, 0]), PCD.DROP];
const num = (v) => (Math.abs(v) < 5e-5 ? "0" : String(Number(v.toFixed(4))));
// [MGOOOOOO] A velocity of speed heading deg, with vz up.
const velocity = (deg, speed, vz = 0) => `A_ChangeVelocity(${num(speed * Math.cos(deg * DEG))}, ${num(speed * Math.sin(deg * DEG))}, ${num(vz)}, CVF_REPLACE)`;

// [MGOOOOOO] A west room to 512 and an east room from 512 + thick to east, met only through the wall between them.
function lane(m, thick = 64, east = 1088) {
  m.room(0, 0, 512, 512, ROOM, (edge) => ({ side: WALL, line: edge === "east" ? {} : SEALED }));
  m.room(512 + thick, 0, east, 512, ROOM, (edge) => ({ side: WALL, line: edge === "west" ? {} : SEALED }));
}
const room = (w = 1088, h = 512) => (m) => m.room(0, 0, w, h, ROOM, () => ({ side: WALL }));

// [MGOOOOOO] A solid pillar standing in a room, walked against the room's turn so the room is on each line's front.
function pillar(m, r, x0, y0, x1, y1) {
  m.wall(x0, y0, x1, y0, r, WALL);
  m.wall(x1, y0, x1, y1, r, WALL);
  m.wall(x1, y1, x0, y1, r, WALL);
  m.wall(x0, y1, x0, y0, r, WALL);
}

// [MGOOOOOO] Walls 64, 8 and 64 thick from x 512 with 24-wide gaps between them, as burrow's MAP16.
function gapsMap(m) {
  const r = m.room(0, 0, 1200, 320, ROOM, () => ({ side: WALL }));
  for (const [x0, x1] of [[512, 576], [600, 608], [632, 696]]) pillar(m, r, x0, 16, x1, 264);
}

// [MGOOOOOO] One room with a block 128 high from x 384 to 512, its top entered and its east side left by a drill flying down.
function blockMap(m) {
  const r = m.room(0, 0, 1088, 256, ROOM, () => ({ side: WALL }));
  m.block(384, 32, 512, 224, { ...ROOM, heightfloor: 128 }, r, () => ({ texturebottom: "STEP1" }));
}

// [MGOOOOOO] Each map: the actors puke 1 spawns at spots (class, x, y, height), later ones spawned `laterAt` tics in, ACS run after them, the player's and the observer's starts, the classes every machine must agree on (with the host each rides, or none), the outcome on the machine that decides, when to read it, a tic to save at offline, and what the player does.
export const MAPS = {
  // [MGOOOOOO] The control: a +USERIPSTATE ripper through a box in flight, entering its Rip state (alpha 0.5) and ripping it a few times.
  MAP01: { title: "Ripping in flight", build: room(), spawn: [["RCBox", 300, 256, 0], ["RCRipper", 100, 256, 24]], settle: 130, saveAt: 20,
    tracked: [["RCRipper"], ["RCBox"]],
    judge: (a) => [...ripped(a, "RCBox", 1, 8), ...ends(a, "RCRipper", (d) => d.x > 1070, "on the east wall"), ...alphaOf(a, "RCRipper", 0.5)] },
  // [MGOOOOOO] A drill wider than the gaps it crosses rips a slim box standing in the first, while inside its run, and enters its Rip state there as it would in flight.
  // [MGOOOOOO] Read again mid-flight past the walls (framesAt), as the Rip state's frame is each machine's own and an explosion's frame follows the server's jump.
  MAP02: { title: "Ripping inside a wall", build: gapsMap, starts: [[64, 300, 0], [64, 280, 0]], spawn: [["RCSlim", 588, 160, 0], ["RCDrillWide", 440, 160, 32]], settle: 110, saveAt: 14,
    tracked: [["RCDrillWide"], ["RCSlim"]], framesAt: 50, framed: ["RCDrillWide"],
    judge: (a) => [...ripped(a, "RCSlim", 1, 12), ...ends(a, "RCDrillWide", (d) => d.x > 1150, "on the east wall"), ...alphaOf(a, "RCDrillWide", 0.5)] },
  // [MGOOOOOO] A drill spent on its first bite (RipperMaxCount 1, +RIPEXPLODEONLIMIT) explodes coming out at the box flush with the far face, the box beyond it untouched.
  MAP03: { title: "Spent coming out of a wall", build: (m) => lane(m), spawn: [["RCBox", FAR + 16, 256, 0], ["RCBoxFar", 800, 256, 0], ["RCDrillOnce", 480, 256, 24]], settle: 60, saveAt: 5,
    tracked: [["RCDrillOnce"], ["RCBox"], ["RCBoxFar"]],
    judge: (a) => [...healthIs(a, "RCBox", 995), ...healthIs(a, "RCBoxFar", 1000), ...ends(a, "RCDrillOnce", (d) => d.x > 568 && d.x < 600, "at the far face")] },
  // [MGOOOOOO] Sticky rippers: one kept to a bite a victim (RipperCount 1) rips a box once and sticks to a walker whose RipLevelMin it is below, one spent on its first bite sticks to the walker it bit; both walkers then walk north, carrying them.
  MAP04: { title: "Sticky rippers", build: room(1088, 768), starts: [[64, 700, 0], [64, 650, 0]], settle: 140, saveAt: 60,
    spawn: [["RCBox", 300, 128, 0], ["RCWalkerTier", 600, 128, 0], ["RCStickyOnce", 100, 128, 24], ["RCWalkerSpent", 600, 384, 0], ["RCStickySpent", 100, 384, 24]],
    after: [PCD.DELAYDIRECT, 70, ...walk(T(1), 0, 6), ...walk(T(3), 0, 6)],
    tracked: [["RCStickyOnce", "RCWalkerTier"], ["RCStickySpent", "RCWalkerSpent"], ["RCBox"], ["RCWalkerTier"], ["RCWalkerSpent"]],
    judge: (a) => [...healthIs(a, "RCBox", 995), ...healthIs(a, "RCWalkerTier", 995), ...healthIs(a, "RCWalkerSpent", 995),
      ...onHost(a, "RCStickyOnce", "RCWalkerTier"), ...onHost(a, "RCStickySpent", "RCWalkerSpent"), ...alphaOf(a, "RCStickyOnce", 0.5), ...alphaOf(a, "RCStickySpent", 1),
      ...movedNorth(a, "RCWalkerTier", 128), ...movedNorth(a, "RCWalkerSpent", 384)] },
  // [MGOOOOOO] Two rippers on the same 45-degree line 24 off their target's centre: inside a box's corner, which is ripped, and outside an octagon's, which is not.
  MAP05: { title: "Past an octagon's corner", build: room(1088, 1024), starts: [[64, 960, 0], [64, 900, 0]], settle: 140, saveAt: 15,
    spawn: [["RCOct", 300, 200, 0], ["RCRipperOct", ...startFor(300, 200, 45, 24, 200), 24], ["RCBox", 300, 700, 0], ["RCRipperBox", ...startFor(300, 700, 45, 24, 200), 24]],
    tracked: [["RCRipperOct"], ["RCRipperBox"], ["RCOct"], ["RCBox"]],
    judge: (a) => [...healthIs(a, "RCOct", 1000), ...ripped(a, "RCBox", 1, 8), ...alphaOf(a, "RCRipperOct", 1), ...alphaOf(a, "RCRipperBox", 0.5)] },
  // [MGOOOOOO] A ripper drill flying straight down into a block's top and out its side, ripping a tall slim box beside it, then refused by the room's floor.
  MAP06: { title: "Down through a floor", build: blockMap, starts: [[64, 224, 0], [64, 192, 0]], spawn: [["RCTall", 530, 128, 0], ["RCDrillDown", 300, 128, 200]], settle: 90, saveAt: 20,
    tracked: [["RCDrillDown"], ["RCTall"]],
    judge: (a) => [...ripped(a, "RCTall", 1, 8), ...ends(a, "RCDrillDown", (d) => d.x > 680 && d.x < 720 && d.z < 2, "on the room's floor"), ...alphaOf(a, "RCDrillDown", 0.5)] },
  // [MGOOOOOO] A client joins while a ripper drill digs for 30 seconds, after it ripped a box in the west room; out of the wall it rips the box at the far face.
  MAP07: { title: "Joined while a ripper digs", online: true, lateJoin: true, build: (m) => lane(m), starts: [[64, 448, 0], [64, 400, 0], [64, 352, 0]], spawn: [["RCBoxWest", 300, 256, 0], ["RCBox", FAR + 16, 256, 0], ["RCDrillSlow", 100, 256, 24]],
    tracked: [["RCDrillSlow"], ["RCBoxWest"], ["RCBox"]],
    judge: (a) => [...healthIs(a, "RCBoxWest", 995), ...healthIs(a, "RCBox", 995), ...ends(a, "RCDrillSlow", (d) => d.x > 1070, "on the east wall"), ...alphaOf(a, "RCDrillSlow", 0.5)] },
  // [MGOOOOOO] A shootable mine stuck on the player's front; a box is put in the way, and the player's own ripper passes the mine and rips the box.
  MAP08: { title: "The player's own ripper", build: room(1024, 512), starts: [[512, 256, 180], [64, 448, 0]], spawn: [["RCTurret", 200, 256, 0]],
    later: [["RCBox", 300, 256, 0]], laterAt: 30, fireAt: 40, settle: 120, saveAt: 45,
    tracked: [["RCMine", "player"], ["RCBox"], ["RCPlayerRipper"]],
    judge: (a) => [...healthIs(a, "RCMine", 10), ...onHost(a, "RCMine", "player"), ...ripped(a, "RCBox", 1, 8), ...ends(a, "RCPlayerRipper", (d) => d.x < 30, "on the west wall")] },
  // [MGOOOOOO] A ripper drill and a shootable sticky drill cross inside a 128 wall: neither touches the other, the ripper ends on the east wall and the other sticks to the west wall whole.
  MAP09: { title: "Crossing in a wall", build: (m) => lane(m, 128), settle: 110, saveAt: 6,
    spawn: [["RCDrillRipEast", 496, 256, 24], ["RCDrillShootWest", 656, 256, 24]], tracked: [["RCDrillRipEast"], ["RCDrillShootWest"]],
    judge: (a) => [...healthIs(a, "RCDrillShootWest", 50), ...stuckWhere(a, "RCDrillShootWest", (d) => d.x < 10, "on the west wall"),
      ...ends(a, "RCDrillRipEast", (d) => d.x > 1070, "on the east wall"), ...alphaOf(a, "RCDrillRipEast", 1)] },
};

const one = (actors, cls) => actors.find((a) => a.c === cls);
// [MGOOOOOO] Exploded and stuck frames, BAL2's for one whose Rip state ran.
const DEAD = ["BAL1E", "BAL2E"];
const STUCK = ["BAL1B", "BAL2B"];

// [MGOOOOOO] The class lost from 5 to 5n health, ripped from one bite to n.
function ripped(actors, cls, least, most) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  return d.health <= 1000 - 5 * least && d.health >= 1000 - 5 * most ? [] : [`its ${cls} has ${d.health} health, not ripped ${least} to ${most} times`];
}

function healthIs(actors, cls, want) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  return d.health === want ? [] : [`its ${cls} has ${d.health} health, not ${want}`];
}

function alphaOf(actors, cls, want) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  return Math.abs(d.alpha - want) < 0.01 ? [] : [`its ${cls} is at alpha ${d.alpha}, not ${want}${want < 1 ? " (its Rip state never entered)" : " (a Rip state entered)"}`];
}

// [MGOOOOOO] The class exploded (frame E) where where says.
function ends(actors, cls, where, what) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  if (!DEAD.includes(d.sprite)) return [`its ${cls} shows ${d.sprite} at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}, ${d.z.toFixed(1)}), not exploded`];
  return where(d) ? [] : [`its ${cls} exploded at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}, ${d.z.toFixed(1)}), not ${what}`];
}

function stuckWhere(actors, cls, where, what) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  if (!STUCK.includes(d.sprite)) return [`its ${cls} shows ${d.sprite}, not stuck`];
  return where(d) ? [] : [`its ${cls} is stuck at (${d.x.toFixed(1)}, ${d.y.toFixed(1)}), not ${what}`];
}

// [MGOOOOOO] The player's body, the actor the player number 0 plays.
const bodyOf = (actors) => actors.find((a) => a.player === 0);
const hostIn = (actors, host) => (host === "player" ? bodyOf(actors) : host ? one(actors, host) : null);

// [MGOOOOOO] The class stuck (frame B, or any for a mine) on its host's west face, 19 to 26 from its centre and level with it.
function onHost(actors, cls, host) {
  const d = one(actors, cls), h = hostIn(actors, host);
  if (!d || !h) return [`holds no ${d ? host : cls}`];
  const dx = d.x - h.x, dy = d.y - h.y;
  const frame = cls === "RCMine" || STUCK.includes(d.sprite);
  return frame && dx < -19 && dx > -26 && Math.abs(dy) < 1 ? [] : [`its ${cls} shows ${d.sprite} at (${dx.toFixed(1)}, ${dy.toFixed(1)}) from its ${host}`];
}

function movedNorth(actors, cls, y0) {
  const d = one(actors, cls);
  if (!d) return [`holds no ${cls}`];
  return d.y > y0 + 16 ? [] : [`its ${cls} stands at y ${d.y.toFixed(1)}, never walked north of ${y0}`];
}

export function buildMap(map) {
  const m = new UdmfMap();
  const { build, spawn, later = [], starts = [[64, 448, 0], [64, 400, 0]] } = MAPS[map];
  build(m);
  spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  later.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: LATER_SPOT_TID + i }));
  starts.forEach(([x, y, angle], i) => m.thing({ x, y, angle, type: i + 1 }));
  return m;
}

// [MGOOOOOO] An actor of the given body and states.
function actor(name, body, states) {
  return `
Actor ${name}
{
${body}
  States
  {
${states}
  }
}
`;
}

// [MGOOOOOO] A projectile set off at vel: frame C once its Rip state is entered on this machine, with alpha 0.5 the server sends, frame B once stuck and E once exploded, BAL2's for one that ripped.
const flier = (name, body, vel) => actor(name, `${body}\n  var int user_ripped;`, `  Spawn:
    BAL1 A -1${vel ? ` NoDelay ${vel}` : ""}
    Stop
  Rip:
    BAL1 C 0 A_SetUserVar("user_ripped", 1)
    BAL1 C -1 A_SetTranslucent(0.5)
    Stop
  Stick:
    BAL1 B 0 A_JumpIf(user_ripped, "StickRipped")
    BAL1 B -1
    Stop
  StickRipped:
    BAL2 B -1
    Stop
  Death:
    BAL1 E 0 A_JumpIf(user_ripped, "DeathRipped")
    BAL1 E -1
    Stop
  DeathRipped:
    BAL2 E -1
    Stop`);

const RIPPER = "  Projectile\n  Radius 4\n  Height 8\n  Damage (5)\n  +RIPPER\n  +USERIPSTATE\n  +NORIPSOUND";
const DRILL = `${RIPPER}\n  +CANBURROW\n  BurrowDistance 256`;
const box = (name, extra = "") => actor(name, `  Radius 16\n  Height 56\n  Health 1000\n  Mass 100000\n  PainChance 0\n  +SOLID\n  +SHOOTABLE\n  +NOBLOOD\n  +DONTTHRUST\n${extra}`,
  "  Spawn:\n    TROO A -1\n    Stop");

export const DECORATE = [
  box("RCBox"), box("RCBoxFar"), box("RCBoxWest"), box("RCOct", "  fua_HitSides 8\n"), box("RCSlim", "  Radius 8\n"), box("RCTall", "  Radius 8\n  Height 128\n"),
  box("RCWalkerTier", "  RipLevelMin 2\n"), box("RCWalkerSpent"),
  flier("RCRipper", RIPPER, velocity(0, 10)),
  flier("RCDrillWide", `${DRILL}\n  Radius 32`, velocity(0, 10)),
  flier("RCDrillOnce", `${DRILL}\n  RipperMaxCount 1\n  +RIPEXPLODEONLIMIT`, velocity(0, 10)),
  flier("RCStickyOnce", `${RIPPER}\n  +STICKY\n  RipperCount 1\n  RipperLevel 1`, velocity(0, 10)),
  flier("RCStickySpent", `${RIPPER}\n  +STICKY\n  RipperMaxCount 1\n  +RIPEXPLODEONLIMIT`, velocity(0, 10)),
  flier("RCRipperOct", RIPPER, velocity(45, 10)),
  flier("RCRipperBox", RIPPER, velocity(45, 10)),
  flier("RCDrillDown", DRILL, "A_ChangeVelocity(8, 0, -4, CVF_REPLACE)"),
  flier("RCDrillSlow", `${DRILL}\n  RipperCount 1\n  BurrowEnterTime 1050`, velocity(0, 10)),
  flier("RCPlayerRipper", `${RIPPER}\n  Speed 10`, null),
  flier("RCDrillRipEast", DRILL, velocity(0, 10)),
  flier("RCDrillShootWest", "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50\n  Radius 4\n  Height 8\n  Damage (5)\n  +STICKY\n  +CANBURROW\n  BurrowDistance 256", velocity(180, 10)),
  flier("RCMine", "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  +STICKY\n  Radius 6\n  Height 12\n  HitRadius 10\n  fua_HitSides 8\n  Health 10\n  Speed 16\n  Damage (1)", null),
  `
Actor RCTurret
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 5
    TNT1 A 0 A_CustomMissile("RCMine", 32, 0, 0, CMF_AIMDIRECTION)
    TNT1 A -1
    Stop
  }
}

Actor RCFireRipper : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_FireCustomMissile("RCPlayerRipper", 0, 0)
    Stop
  }
}
`,
].join("");

// [MGOOOOOO] Script 1, puked once the level is up, spawns the map's actors facing east with tids from ACTOR_TID, its later ones laterAt tics on, then runs its after code.
export function behavior(map) {
  const { spawn, later = [], laterAt = 0, after = [] } = MAPS[map];
  const strings = [...spawn.map(([cls]) => cls), ...later.map(([cls]) => cls)];
  const code = spawn.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [i, SPOT_TID + i, T(i), 0]), PCD.DROP]);
  const lateCode = later.length ? [PCD.DELAYDIRECT, laterAt, ...later.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [spawn.length + i, LATER_SPOT_TID + i, T(spawn.length + i), 0]), PCD.DROP])] : [];
  return acsScripts([{ code: [...code, ...lateCode, ...after, PCD.TERMINATE], open: false, number: 1 }], strings, { enhanced: true });
}

export function buildRipComboPk3(maps = Object.keys(MAPS)) {
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
  ]);
}

// [MGOOOOOO] How far a client's resting copy may sit from the server's, as a savegame's run may from the plain run's.
export const REST_UNITS = 2;

// [MGOOOOOO] What one machine's tracked actors differ in from the deciding machine's: missing, resting elsewhere, off the offset from their own host, or another health, frame (unless frames is off) or alpha.
export function judgeCopies(map, server, client, { frames = true } = {}) {
  const faults = [];
  for (const [cls, host] of MAPS[map].tracked) {
    const s = one(server, cls), c = one(client, cls);
    if (!s) { faults.push(`the server holds no ${cls}`); continue; }
    if (!c) { faults.push(`holds no ${cls}`); continue; }
    const apart = Math.hypot(s.x - c.x, s.y - c.y, s.z - c.z);
    if (apart > REST_UNITS) faults.push(`its ${cls} rests at (${c.x.toFixed(1)}, ${c.y.toFixed(1)}, ${c.z.toFixed(1)}), ${apart.toFixed(1)} from the server's`);
    const sh = hostIn(server, host), ch = hostIn(client, host);
    if (sh && ch) {
      const off = Math.hypot(c.x - ch.x - (s.x - sh.x), c.y - ch.y - (s.y - sh.y), c.z - ch.z - (s.z - sh.z));
      if (off > 1) faults.push(`its ${cls} sits ${off.toFixed(1)} off the server's offset from its ${host}`);
    }
    if (s.health !== c.health) faults.push(`its ${cls} has ${c.health} health where the server's has ${s.health}`);
    if (frames && s.sprite !== c.sprite) faults.push(`its ${cls} shows ${c.sprite} where the server's shows ${s.sprite}`);
    if (Math.abs(s.alpha - c.alpha) > 0.01) faults.push(`its ${cls} is at alpha ${c.alpha} where the server's is at ${s.alpha}`);
  }
  return faults;
}

// [MGOOOOOO] What a client's classes show mid-flight that the server's do not: a Rip state's frame one machine entered and the other did not.
export function judgeFrames(server, client, classes) {
  return classes.flatMap((cls) => {
    const s = one(server, cls), c = one(client, cls);
    if (!s || !c) return [`mid-flight ${s ? "it" : "the server"} holds no ${cls}`];
    return s.sprite === c.sprite ? [] : [`mid-flight its ${cls} shows ${c.sprite} where the server's shows ${s.sprite}`];
  });
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

// [MGOOOOOO] The plain offline run's actors by map, which the saved run of the same map must match.
const plainRuns = new Map();

// [MGOOOOOO] Offline: puked, saved saveAt tics on and loaded on the saved side, the player firing at fireAt, read at settle on the map's clock and judged by the map's rules, the saved run against the plain one too.
export async function judgeLaunch(c, inst, label) {
  const [map, side] = label.split(" ");
  const { saveAt, fireAt, settle = 120 } = MAPS[map];
  const exec = (text) => cap.exec(c, text, { quietMs: 300 });
  const start = Number((await c.rpc("sim.tic", {})).leveltime);
  await exec("puke 1");
  const steps = [...(side === "saved" ? [[saveAt, "save"]] : []), ...(fireAt ? [[fireAt, "fire"]] : [])].sort((a, b) => a[0] - b[0]);
  for (const [at, what] of steps) {
    await cap.waitLevelTime(c, start + at);
    if (what === "fire") { await exec("give RCFireRipper"); continue; }
    await exec("save fuactl_ripcombo.zds");
    await cap.waitTics(c, 5);
    await exec("load fuactl_ripcombo.zds");
    await cap.waitInLevel(c, undefined, { pressThrough: true });
  }
  await cap.waitLevelTime(c, start + settle, { timeoutMs: holdWaitMs(settle) });
  const actors = await actorsOf(c, { all: 1 });
  const faults = MAPS[map].judge(actors);
  if (side === "plain") plainRuns.set(map, actors);
  else if (plainRuns.has(map)) faults.push(...judgeCopies(map, plainRuns.get(map), actors).map((f) => `against the plain run ${f}`));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: as the rules say${side === "saved" ? ", and as the plain run" : ""}`, failed: 0 };
}

// [MGOOOOOO] Polls the server until fn holds of its actors, or two minutes of play have gone by.
async function waitServer(sc, fn) {
  for (let i = 0; i < 1400; i++) {
    if (fn(await actorsOf(sc))) return;
    await cap.waitTics(sc, 3);
  }
}

// [MGOOOOOO] Hosted: the server's script, a joiner while the drill digs, the player's shot from their own client; every machine read once all rests, a client as it draws its actors.
export async function judgeNetplay(set, label, { map, config = {} }) {
  const sc = set.server.c;
  const { lateJoin, fireAt, settle = 120 } = MAPS[map];
  const mirrors = snapLevel(config) > 0;
  const drawnOf = async (c) => drawnRows(await actorsOf(c, mirrors ? { mirrors: 1 } : {}), mirrors);
  const own = [];
  let midway = null;
  // [MGOOOOOO] A joiner's copy holds no user variable the server's set before it came, so its frame says nothing of the rips before the join.
  const before = set.clients.length;
  if (lateJoin) {
    // [MGOOOOOO] Fired a second into the join, the drill rips the west box and digs while the joiner connects and takes its full update.
    const joining = addClient(set, { role: "player" });
    await cap.waitTics(sc, 35);
    await cap.exec(sc, "puke 1");
    await joining;
    const drill = one(await actorsOf(sc), "RCDrillSlow");
    if (!drill || drill.x > 584) own.push(`the joiner arrived with the drill ${drill ? `already out at x ${drill.x.toFixed(1)}` : "gone"}`);
    await waitServer(sc, (a) => DEAD.includes(one(a, "RCDrillSlow")?.sprite));
    await cap.waitTics(sc, 35);
  } else {
    await cap.exec(sc, "puke 1");
    // [MGOOOOOO] The player's shot and the mid-flight frames' read, in the order of their tics.
    const steps = [...(fireAt ? [[fireAt, "fire"]] : []), ...(MAPS[map].framesAt ? [[MAPS[map].framesAt, "frames"]] : [])].sort((a, b) => a[0] - b[0]);
    let at = 0;
    for (const [t, what] of steps) {
      await cap.waitTics(sc, t - at);
      at = t;
      if (what === "fire") await cap.exec(set.clients.find((c) => c.role === "player").c, "give RCFireRipper", { quietMs: 120 });
      else midway = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
    }
    await cap.waitTics(sc, settle - at);
  }
  const reads = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
  own.push(...MAPS[map].judge(reads[0]));
  const lines = [own.length ? `FAIL ${label} server: ${own.join("; ")}` : `PASS ${label} server: as the rules say`];
  let failed = own.length ? 1 : 0;
  for (const [i, c] of set.clients.entries()) {
    const faults = [...(midway ? judgeFrames(midway[0], midway[i + 1], MAPS[map].framed) : []), ...judgeCopies(map, reads[0], reads[i + 1], { frames: i < before })];
    const name = `${label} ${c.role} player ${c.player}${i < before ? "" : " (joined)"}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: as the server's`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

export const SIDES = [{ name: "plain", launchCvars: { ...MUTE, sv_nomonsters: 0 } }, { name: "saved", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "ping100", players: 1, observers: 1, lag: "100,100", serverCvars: LEGACY_SERVER_CVARS },
];

export const ONLINE_ONLY = Object.keys(MAPS).filter((map) => MAPS[map].online);

runScenarioIfMain(import.meta.url, () => ({ name: "ripcombo", wad: buildRipComboPk3(), maps: Object.keys(MAPS), onlineOnly: ONLINE_ONLY, sides: SIDES, configs: CONFIGS,
  judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
