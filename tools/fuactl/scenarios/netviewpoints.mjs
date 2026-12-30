// [Kaori-Chani] Monsters past the snapshot's cull, or behind the player, that a portal, a chain of
// portals, a wall mirror, a skybox, a skybox in a mirror or a mirror in a skybox, a camera's
// screen or a sector stack, the player's own or one in a skybox or a mirror, shows: exit 0 when
// the client has each as the server had it a few tics before, with the blood of a fight, and those
// nothing shows stay on the slow refresh. A crowd in plain view, farther than what is shown, wants
// more than each frame's budget, as only then does anything wait. On some of the maps every mirror
// must do a near one's work too, as all that is far away is seen from near.
//
// usage:  node scenarios/netviewpoints.mjs [--map MAP01] [--config snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acs0, acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { SNAP_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { recordServerHistory } from "../src/netdiff.mjs";
import { who, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

// [Kaori-Chani] fua_snap_cull_dist, and how far apart the rooms are, past it from one another.
export const CULL = 4096, APART = 7000;
export const ED = { ZxWalker: 20601, ZxImp: 20602, ZxGunner: 20603 };
const CROWD_ED = 20604;
// [Kaori-Chani] The frame's budget in bytes, how many want it, and how far ahead of the player they
// are: a ring past everything shown, inside the cull and near enough for a client's near work.
export const BUDGET = 500, CROWD = 150, CROWD_AHEAD = 2100;
// [Kaori-Chani] None dies, so each is there for the whole window, and what hurts one shows.
export const DECORATE = `
Actor ZxWalker : Zombieman ${ED.ZxWalker}
{
  Health 1000000
  States
  {
  Spawn:
    POSS A 1
  See:
    POSS AABBCCDD 3 A_Wander
    Loop
  }
}

Actor ZxImp : DoomImp ${ED.ZxImp}
{
  Health 1000000
  PainChance 200
}

Actor ZxGunner : Zombieman ${ED.ZxGunner}
{
  Health 1000000
  PainChance 200
}
`;

// [Kaori-Chani] One of the crowd, moving in every tic.
export const CROWDER = `
Actor ZxCrowder : Zombieman ${CROWD_ED}
{
  Speed 2
  -SOLID
  States
  {
  Spawn:
    POSS A 1
  See:
    POSS A 1 A_Wander
    Loop
  }
}
`;

const FLOOR = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { side: { texturemiddle: "STARTAN2" } };
const portalTo = (id, dest) => ({ ...WALL,
  line: { special: SPECIAL.Line_SetPortal, id, arg0: dest, arg1: id, arg2: 0, arg3: 0 } });
const entry = (id) => ({ ...WALL, line: { id } });

// [Kaori-Chani] Three to a room, apart enough to walk about.
const walkers = (m, x, y) => [[128, 160], [256, 256], [384, 352]].forEach(([dx, dy]) =>
  m.thing({ x: x + dx, y: y + dy, angle: 90, type: ED.ZxWalker }));
const box = (x0, y0, x1, y1) => ({ x0, y0, x1, y1 });
// [Kaori-Chani] The player facing north, and the crowd's room ahead of them.
function player(m, x, y) {
  m.thing({ x, y, angle: 90, type: 1 });
  const x0 = x - 600, y0 = y + CROWD_AHEAD;
  m.room(x0, y0, x0 + 1200, y0 + 528, FLOOR, () => WALL);
  for (let i = 0; i < CROWD; i++)
    m.thing({ x: x0 + 40 + (i % 15) * 80, y: y0 + 40 + Math.floor(i / 15) * 48, angle: 90,
      type: CROWD_ED });
}

const THING_HATE = 177, HATE_IGNORING_PLAYERS = 5;
const SIDES = { imps: 10, gunners: 20 };
const hate = [...callSpecial(THING_HATE, [SIDES.imps, SIDES.gunners, HATE_IGNORING_PLAYERS]),
  ...callSpecial(THING_HATE, [SIDES.gunners, SIDES.imps, HATE_IGNORING_PLAYERS]), PCD.TERMINATE];

// [Kaori-Chani] Upstream's lineportalfar yard and arena: the yard's north wall shows the arena
// through its south wall, where imps and gunners set on each other by a script fight.
function fight(m) {
  m.room(0, 0, 1024, 1024, FLOOR, (e) => (e === "north" ? portalTo(1, 2) : WALL));
  m.room(9000, 0, 10024, 2048, FLOOR, (e) => (e === "south" ? entry(2) : WALL));
  for (let i = 0; i < 3; i++) {
    m.thing({ x: 9256 + i * 256, y: 640, angle: 90, type: ED.ZxGunner, id: SIDES.gunners });
    m.thing({ x: 9256 + i * 256, y: 1536, angle: 270, type: ED.ZxImp, id: SIDES.imps });
  }
  player(m, 512, 640);
  return acs0(hate);
}

// [Kaori-Chani] A room's corner: four to a row, as a map ends at 32,768 units.
const rowX = (i) => (i % 4) * APART, rowY = (i) => -Math.floor(i / 4) * APART;

// [Kaori-Chani] A screen on the player's wall, and the camera it shows far off, its room's sides
// fighting before it.
const CAMERA_SCRIPT = 2, CAMERA_TID = 5, SCREEN = "ZXCAM", CAMERA_FOV = 90;
export const ANIMDEFS = `cameratexture ${SCREEN} 256 128 fit 128 64\n`;
function camera(m) {
  m.room(0, 0, 512, 512, FLOOR, (e) =>
    (e === "north" ? { side: { texturemiddle: SCREEN } } : WALL));
  m.room(9000, -7000, 10024, -5976, FLOOR, () => WALL);
  m.thing({ x: 9512, y: -6960, height: 48, angle: 90, type: THING.MapSpot, id: CAMERA_TID });
  for (let i = 0; i < 3; i++) {
    m.thing({ x: 9384 + i * 128, y: -6600, angle: 90, type: ED.ZxGunner, id: SIDES.gunners });
    m.thing({ x: 9320 + i * 192, y: -6200, angle: 270, type: ED.ZxImp, id: SIDES.imps });
  }
  player(m, 256, 256);
  return acsScripts([{ number: 1, type: SCRIPT.OPEN, code: hate },
    { number: CAMERA_SCRIPT, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, CAMERA_TID,
      PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, CAMERA_FOV, PCD.SETCAMERATOTEXTURE, PCD.TERMINATE] }],
  [SCREEN]);
}

// [Kaori-Chani] Six rooms, each one's portal leading into the next, the third entered from
// its west and left by its east; a line in the first shows a seventh room only from its back.
export const ROOMS = 6, TURNED = 2, BACK_ROOM = 7;
function chain(m) {
  for (let i = 0; i < ROOMS; i++) {
    const way = (i === TURNED) ? { from: "west", to: "east" } : { from: "south", to: "north" };
    const room = m.room(rowX(i), rowY(i), rowX(i) + 512, rowY(i) + 512, FLOOR, (e) => {
      if (e === way.to && i + 1 < ROOMS) return portalTo(20 + i, 10 + i + 1);
      return (e === way.from && i > 0) ? entry(10 + i) : WALL;
    });
    if (i === 0) {
      const back = portalTo(40, 10 + BACK_ROOM);
      m.opening(64, 384, 192, 384, room, room, back.side, back.side, back.line);
    } else walkers(m, rowX(i), rowY(i));
  }
  m.room(rowX(BACK_ROOM), rowY(BACK_ROOM), rowX(BACK_ROOM) + 512, rowY(BACK_ROOM) + 512, FLOOR,
    (e) => (e === "south" ? entry(10 + BACK_ROOM) : WALL));
  walkers(m, rowX(BACK_ROOM), rowY(BACK_ROOM));
  player(m, 256, 448);
}

// [Kaori-Chani] A long hall with a mirror at its north end, the player before it and the walkers
// behind the player, past the 1,024 units the view cone lets by.
function mirror(m) {
  m.room(0, 0, 768, 1700, FLOOR, (e) => (e === "north"
    ? { ...WALL, line: { special: SPECIAL.Line_Mirror } } : WALL));
  m.block(8, 640, 760, 648, FLOOR, 0, () => ({}), () => ({}),
    () => ({ blockmonsters: true }));
  walkers(m, 128, 0);
  player(m, 384, 1600);
}

// [Kaori-Chani] A room under the open sky, and the skybox's own room far off with walkers in it.
function skybox(m) {
  m.room(0, 0, 1024, 1024, { ...FLOOR, textureceiling: "F_SKY1" }, () => WALL);
  m.room(9000, 0, 9512, 512, FLOOR, () => WALL);
  m.thing({ x: 9256, y: 64, height: 64, angle: 0, type: THING.SkyViewpoint });
  walkers(m, 9000, 0);
  player(m, 512, 512);
}

// [Kaori-Chani] A yard under the open sky and the skybox's own hall far off, its walkers behind the
// view of it a player facing north has, past the 1,024 units the cone lets by: only a mirror shows
// them, the yard's north wall or the hall's.
export const HALL = { x: 9000, length: 1800, view: 1700, pen: 640 };
const MIRROR = { ...WALL, line: { special: SPECIAL.Line_Mirror } };
function skyHall(m, mirrorIn) {
  const north = (name) => (e) => (e === "north" && name === mirrorIn ? MIRROR : WALL);
  m.room(0, 0, 1024, 1024, { ...FLOOR, textureceiling: "F_SKY1" }, north("yard"));
  m.room(HALL.x, 0, HALL.x + 768, HALL.length, FLOOR, north("hall"));
  m.block(HALL.x + 8, HALL.pen, HALL.x + 760, HALL.pen + 8, FLOOR, 0, () => ({}), () => ({}),
    () => ({ blockmonsters: true }));
  m.thing({ x: HALL.x + 384, y: HALL.view, height: 64, angle: 0, type: THING.SkyViewpoint });
  walkers(m, HALL.x + 128, 0);
  player(m, 512, 512);
}

// [Kaori-Chani] A hall whose far wall is sixteen portals, each to a room whose own far wall is four
// more into others, so far more could be seen than the cap lets by and the nearest must win.
export const MANY = 16, STRIP = 128, ONWARD = 4;
const manyX = (i) => (1 + (i % 4)) * APART;
const manyY = (i) => (Math.floor(i / 4) - 1) * APART;
const MANY_IN = 100, MANY_OUT = 200;
function manyRoom(m, x, y, strips, inId, to) {
  const s = m.sector(FLOOR), w = strips * STRIP, mid = x + w / 2;
  for (let k = 0; k < strips; k++) {
    const p = to(k);
    m.wall(x + k * STRIP, y + 512, x + (k + 1) * STRIP, y + 512, s, p.side, p.line);
  }
  m.wall(x + w, y + 512, x + w, y, s, WALL.side);
  m.wall(x + w, y, mid + STRIP / 2, y, s, WALL.side);
  m.wall(mid + STRIP / 2, y, mid - STRIP / 2, y, s, WALL.side, inId ? { id: inId } : {});
  m.wall(mid - STRIP / 2, y, x, y, s, WALL.side);
  m.wall(x, y, x, y + 512, s, WALL.side);
}
function many(m) {
  manyRoom(m, 0, 0, MANY, 0, (k) => portalTo(MANY_OUT + k, MANY_IN + k));
  for (let i = 0; i < MANY; i++) {
    manyRoom(m, manyX(i), manyY(i), ONWARD, MANY_IN + i, (k) =>
      portalTo(MANY_OUT + MANY + i * ONWARD + k, MANY_IN + (i + 1 + k * 5) % MANY));
    walkers(m, manyX(i), manyY(i));
  }
  player(m, MANY * STRIP / 2, 96);
}

// [Kaori-Chani] A room whose ceiling is a stack to one above it and that one's to another, and
// whose floor is a stack to one below, each APART from the next along x as they are drawn as one.
const STACK_X = { player: 0, above: APART, top: 2 * APART, below: -APART };
function stacks(m) {
  const floors = { below: -256, player: 0, above: 256, top: 512 };
  for (const [name, x] of Object.entries(STACK_X)) {
    const z = floors[name];
    m.room(x, 0, x + 512, 512, { ...FLOOR, heightfloor: z, heightceiling: z + 256 }, () => WALL);
    if (name !== "player") walkers(m, x, 0);
  }
  [["below", "player"], ["player", "above"], ["above", "top"]].forEach(([low, high], i) => {
    m.thing({ x: STACK_X[low] + 64, y: 64, angle: 0, type: THING.LowerStackLookOnly, id: 7 + i });
    m.thing({ x: STACK_X[high] + 64, y: 64, angle: 0, type: THING.UpperStackLookOnly, id: 7 + i });
  });
  player(m, 256, 64);
}
const stackRoom = (name) => box(STACK_X[name], 0, STACK_X[name] + 512, 512);

// [Kaori-Chani] The things that join a low room's ceiling to the floor of the one above it.
function stackPair(m, lowX, highX, id) {
  m.thing({ x: lowX + 64, y: 64, angle: 0, type: THING.LowerStackLookOnly, id });
  m.thing({ x: highX + 64, y: 64, angle: 0, type: THING.UpperStackLookOnly, id });
}
const UPSTAIRS = { ...FLOOR, heightfloor: 256, heightceiling: 512 };

// [Kaori-Chani] A skybox's own room whose ceiling is a stack to one above it, the walkers in that.
export const SKY_STACK = { low: 9000, high: 9000 + APART };
function skyStack(m) {
  m.room(0, 0, 1024, 1024, { ...FLOOR, textureceiling: "F_SKY1" }, () => WALL);
  m.room(SKY_STACK.low, 0, SKY_STACK.low + 512, 512, FLOOR, () => WALL);
  m.room(SKY_STACK.high, 0, SKY_STACK.high + 512, 512, UPSTAIRS, () => WALL);
  stackPair(m, SKY_STACK.low, SKY_STACK.high, 7);
  m.thing({ x: SKY_STACK.low + 256, y: 64, height: 64, angle: 0, type: THING.SkyViewpoint });
  walkers(m, SKY_STACK.high, 0);
  player(m, 512, 512);
}

// [Kaori-Chani] The mirror's hall with a stack for a ceiling, the walkers upstairs at its far end,
// behind the player and past the cone, so of the player's two views up there only the mirror's
// faces them.
function mirrorStack(m) {
  m.room(0, 0, 768, 1700, FLOOR, (e) => (e === "north" ? MIRROR : WALL));
  m.room(APART, 0, APART + 768, 1700, UPSTAIRS, () => WALL);
  m.block(APART + 8, 640, APART + 760, 648, UPSTAIRS, 0, () => ({}), () => ({}),
    () => ({ blockmonsters: true }));
  stackPair(m, 0, APART, 7);
  walkers(m, APART + 128, 0);
  player(m, 384, 1600);
}

const room = (i) => box(rowX(i), rowY(i), rowX(i) + 512, rowY(i) + 512);
const hallPen = box(HALL.x, 0, HALL.x + 768, HALL.pen + 8);
// [Kaori-Chani] Each map's groups by where they stand, and whether anything shows them.
export const MAPS = {
  MAP01: { title: "A fight through a portal", build: fight, blood: true, allNear: true,
    groups: [{ name: "the fight", at: box(9000, 0, 10024, 2048), shown: true }] },
  MAP02: { title: "Through four portals", build: chain, groups: [
    { name: "the first room", at: room(1), shown: true },
    { name: "the turned room", at: room(TURNED), shown: true },
    { name: "the fourth room", at: room(4), shown: true },
    { name: "the fifth room", at: room(5), shown: false },
    { name: "the room behind a portal's back", at: room(BACK_ROOM), shown: false }] },
  MAP03: { title: "In a mirror", build: mirror,
    groups: [{ name: "the hall behind", at: box(0, 0, 768, 648), shown: true }] },
  MAP04: { title: "In a skybox", build: skybox, allNear: true,
    groups: [{ name: "the skybox's room", at: box(9000, 0, 9512, 512), shown: true }] },
  MAP05: { title: "Many portals", build: many,
    groups: [6, 7, 8, 9].map((i) => ({ name: `room ${i} of sixteen`, shown: true,
      at: box(manyX(i), manyY(i), manyX(i) + 512, manyY(i) + 512) })) },
  MAP06: { title: "On a camera's screen", build: camera, puke: CAMERA_SCRIPT, blood: true,
    allNear: true,
    groups: [{ name: "the fight on the screen", shown: true,
      at: box(9000, -7000, 10024, -5976) }] },
  MAP07: { title: "Through sector stacks", build: stacks, allNear: true, groups: [
    { name: "the room above", at: stackRoom("above"), shown: true },
    { name: "the room above that", at: stackRoom("top"), shown: true },
    { name: "the room below", at: stackRoom("below"), shown: true }] },
  MAP08: { title: "A skybox in a mirror", build: (m) => skyHall(m, "yard"),
    groups: [{ name: "the skybox's hall behind", at: hallPen, shown: true }] },
  MAP09: { title: "A mirror in a skybox", build: (m) => skyHall(m, "hall"),
    groups: [{ name: "the hall behind the skybox's view", at: hallPen, shown: true }] },
  MAP10: { title: "A stack in a skybox", build: skyStack, allNear: true,
    groups: [{ name: "the room above the skybox's", shown: true,
      at: box(SKY_STACK.high, 0, SKY_STACK.high + 512, 512) }] },
  MAP11: { title: "A stack in a mirror", build: mirrorStack,
    groups: [{ name: "upstairs behind", at: box(APART, 0, APART + 768, 648), shown: true }] },
};

export function buildPk3() {
  const lump = (map) => {
    const m = new UdmfMap();
    const behavior = MAPS[map].build(m);
    return wad(mapLumps(map, m, behavior ? { behavior } : {}));
  };
  return pk3([
    ...Object.keys(MAPS).map((map) => ({ name: `maps/${map}.wad`, data: lump(map) })),
    { name: "decorate.txt", data: DECORATE + CROWDER },
    { name: "animdefs.txt", data: ANIMDEFS },
    { name: "mapinfo.txt", data: Object.entries(MAPS)
      .map(([map, { title }]) => `map ${map} "${title}"\n{\n}\n`).join("") },
  ]);
}

// [Kaori-Chani] Tics waited first, seconds watched, how near counts as where the server had it, and
// how far back is looked for that: past the slow refresh's 70 tics.
export const SETTLE = 70, SECONDS = 12, NEAR = 12, BACK = 105;
// [Kaori-Chani] A shown monster is this many tics old at most nine times in ten; one that isn't is
// older than SLOW one time in ten, so it wasn't sent as if it were.
export const FRESH = 20, SLOW = 30;

export const inBox = (b, a) => a.x > b.x0 && a.x < b.x1 && a.y > b.y0 && a.y < b.y1;

// [Kaori-Chani] Tics a mirror's frame may be off, as it runs its own states.
export const PHASE = 3;
// [Kaori-Chani] How many tics before `tic` the server had this actor where the client has it, and
// whether in its frame about then; null when the history doesn't reach back or it hasn't moved.
export function ageOf(byTic, tic, row) {
  const at = (t) => byTic.get(t)?.get(row.netid);
  const now = at(tic), was = at(tic - BACK);
  if (!now || !was) return null;
  let moved = false, age = BACK, frame = false;
  for (let off = -PHASE; off <= PHASE; off++)
    frame = frame || at(tic + off)?.sprite === row.sprite;
  for (let back = 0; back < BACK; back++) {
    const s = at(tic - back);
    if (!s) continue;
    moved = moved || Math.hypot(s.x - now.x, s.y - now.y) > NEAR * 2;
    if (Math.hypot(s.x - row.x, s.y - row.y) <= NEAR) age = Math.min(age, back);
  }
  return moved ? { age, frame } : null;
}

export const quantile = (list, q) => {
  const s = [...list].sort((a, b) => a - b);
  return s.length ? s[Math.min(s.length - 1, Math.floor(q * s.length))] : NaN;
};

// [Kaori-Chani] One group's figures over a client's samples, by the server's history.
export function groupStats(group, history, samples) {
  const byTic = new Map(history.map((h) => [h.tic, new Map(h.actors.map((a) => [a.netid, a]))]));
  const ids = new Set(history.flatMap((h) => h.actors)
    .filter((a) => ED[a.c] && inBox(group.at, a)).map((a) => a.netid));
  const ages = [];
  let frames = 0;
  for (const s of samples)
    for (const row of s.actors) {
      const r = ids.has(row.netid) ? ageOf(byTic, s.tic, row) : null;
      if (!r) continue;
      ages.push(r.age);
      frames += r.frame ? 1 : 0;
    }
  return { count: ages.length, half: quantile(ages, 0.5), most: quantile(ages, 0.9),
    frames: ages.length ? frames / ages.length : 0 };
}

export const FEWEST = 30, FRAMES = 0.9;
export function groupFaults(group, s) {
  if (s.count < FEWEST) return [`${group.name}: only ${s.count} samples, so it wasn't judged`];
  if (!group.shown)
    return (s.most > SLOW) ? []
      : [`${group.name}: ${s.most} tics old nine times in ten, as if something showed it`];
  const faults = [];
  if (s.most > FRESH)
    faults.push(`${group.name}: ${s.half} tics old at the half and ${s.most} nine times in ten`);
  if (s.frames < FRAMES)
    faults.push(`${group.name}: in the server's frame ${Math.round(100 * s.frames)}% of the time`);
  return faults;
}

// [Kaori-Chani] In how many of its samples a machine had blood in the box.
export const bloodSeen = (samples, at) =>
  samples.filter((s) => s.actors.some((a) => /^Blood/.test(a.c) && inBox(at, a))).length;

// [Kaori-Chani] A client's mirrors by how near their work says they are, from its log's last
// report; null without one.
export function lastTiers(log) {
  const m = [...log.matchAll(
    /ghostframe: \d+ mirrors \| near (\d+) \(max \d+\) mid (\d+) far (\d+)/g)].at(-1);
  return m ? { near: Number(m[1]), mid: Number(m[2]), far: Number(m[3]) } : null;
}
export function tierFaults(t) {
  if (!t) return ["no report of its mirrors' tiers"];
  return (t.mid || t.far)
    ? [`${t.far} mirrors do a far one's work and ${t.mid} a middling one's`] : [];
}

async function watchClient(c, seconds) {
  const samples = [];
  const until = Date.now() + seconds * 1000;
  while (Date.now() < until) {
    const [net, r] = await Promise.all([c.rpc("net.state", {}),
      c.rpc("world.actors", { limit: 100000, all: true })]);
    samples.push({ tic: net.serverTic, actors: r?.actors || [] });
    await cap.sleep(60);
  }
  return samples;
}

export async function judgeNetplay(set, label, { map }) {
  const sc = set.server.c;
  if (MAPS[map].puke) await cap.exec(sc, `puke ${MAPS[map].puke}`, { quietMs: 100 });
  await cap.waitTics(sc, SETTLE);
  if (MAPS[map].allNear)
    for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 3", { quietMs: 100 });
  const [history, ...seen] = await Promise.all([recordServerHistory(sc, { seconds: SECONDS }),
    ...set.clients.map((m) => watchClient(m.c, SECONDS))]);
  const faults = [], told = [];
  set.clients.forEach((m, i) => {
    for (const g of MAPS[map].groups) {
      const s = groupStats(g, history, seen[i]);
      faults.push(...groupFaults(g, s).map((f) => `${who(m)}: ${f}`));
      told.push(`${who(m)}, ${g.name}: ${s.half} and ${s.most} tics old, `
        + `${Math.round(100 * s.frames)}% in frame of ${s.count}`);
    }
    if (MAPS[map].allNear) {
      const t = lastTiers(readEngineLog(m.inst));
      faults.push(...tierFaults(t).map((f) => `${who(m)}: ${f}`));
      if (t) told.push(`${t.near} near, ${t.mid} middling and ${t.far} far mirrors`);
    }
    if (MAPS[map].blood) {
      const n = bloodSeen(seen[i], MAPS[map].groups[0].at);
      if (!n) faults.push(`${who(m)}: no blood in ${seen[i].length} samples of the fight`);
      told.push(`blood in ${n} of ${seen[i].length} samples`);
    }
  });
  const r = result(label, faults, told.join("; "));
  return faults.length ? { ...r, line: `${r.line} (${told.join("; ")})` } : r;
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_maxbytes: BUDGET };
export const CONFIGS = [
  { name: "snap3", players: 1, serverCvars: level3 },
  { name: "snap3ping100", players: 1, lag: "100", serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netviewpoints", wad: buildPk3(),
  maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
