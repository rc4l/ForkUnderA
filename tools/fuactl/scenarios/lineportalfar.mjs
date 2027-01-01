// [Doruk-Aksoy] A visual line portal onto an arena over 4,096 units from the player, where imps and zombiemen fight from the start: exit 0 when the portal leads to the arena's wall and the arena's monsters move and wound each other there.
// [Doruk-Aksoy] Its map is the base for the netcode's far-side view points, whose netgame scenario judges what a client is sent of the arena.
//
// usage:  node scenarios/lineportalfar.mjs [port], or fuactl scenarios lineportalfar
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";

export const PORTAL_ID = 1;
export const DEST_ID = 2;
// [Doruk-Aksoy] The arena's west edge, far past 4,096 units from anywhere in the yard.
export const ARENA = { x0: 9000, y0: 0, x1: 10024, y1: 2048 };
export const START = { x: 512, y: 128 };
export const FAR = 4096;
// [Doruk-Aksoy] Each side's tid, and Thing_Hate's type 5: the hatee alone, players never.
export const TID = { imps: 10, zombies: 20 };
const THING_HATE = 177, HATE_IGNORING_PLAYERS = 5;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const ARENA_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };
const WALL = { side: { texturemiddle: "STARTAN2" } };
const ARENA_WALL = { side: { texturemiddle: "BRICK1" } };

// [Doruk-Aksoy] The yard's north wall shows the arena through the arena's south wall, so the eye moves with no turn.
export function buildLinePortalFarMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, YARD, (e) => (e === "north"
    ? { ...WALL, line: { special: SPECIAL.Line_SetPortal, id: PORTAL_ID, arg0: DEST_ID, arg1: PORTAL_ID, arg2: 0, arg3: 0 } } : WALL));
  m.room(ARENA.x0, ARENA.y0, ARENA.x1, ARENA.y1, ARENA_ROOM, (e) => (e === "south" ? { ...ARENA_WALL, line: { id: DEST_ID } } : ARENA_WALL));
  // [Doruk-Aksoy] Zombiemen near the portal's side and imps across the arena, each row facing the other.
  for (let i = 0; i < 3; i++) {
    m.thing({ x: ARENA.x0 + 256 + i * 256, y: 640, angle: 90, type: THING.Zombieman, id: TID.zombies });
    m.thing({ x: ARENA.x0 + 256 + i * 256, y: 1536, angle: 270, type: THING.DoomImp, id: TID.imps });
  }
  m.thing({ x: START.x, y: START.y, angle: 90, type: 1 });
  // [Doruk-Aksoy] An OPEN script sets each side on the other.
  const code = [...callSpecial(THING_HATE, [TID.imps, TID.zombies, HATE_IGNORING_PLAYERS]), ...callSpecial(THING_HATE, [TID.zombies, TID.imps, HATE_IGNORING_PLAYERS]), PCD.TERMINATE];
  return { map: m, behavior: acs0(code) };
}

export function buildLinePortalFarWad() {
  const { map, behavior } = buildLinePortalFarMap();
  return wad(mapLumps("MAP01", map, { behavior }));
}

// [Doruk-Aksoy] The index of the line carrying `id`, as the engine numbers lines.
export function lineIndexOf(map, id) {
  return map.lines.findIndex((l) => l.id === id);
}

const inArena = (a) => a.x > ARENA.x0 && a.x < ARENA.x1 && a.y > ARENA.y0 && a.y < ARENA.y1;
// [Doruk-Aksoy] world.actors names the zombieman "Zombieman", so classes are matched whatever their case.
const fighter = (a) => ["doomimp", "zombieman"].includes(String(a.c).toLowerCase());

// [Doruk-Aksoy] The arena's fighters as the map places them, unhurt.
export function placedFighters(map) {
  const kinds = { [THING.Zombieman]: { c: "zombieman", health: 20 }, [THING.DoomImp]: { c: "doomimp", health: 60 } };
  return map.things.filter((t) => kinds[t.type] && inArena(t)).map((t) => ({ ...kinds[t.type], x: t.x, y: t.y }));
}

// [Doruk-Aksoy] What is wrong with the arena against how the map placed it, which holds however late a busy machine first looks: none there, none moved or none wounded.
export function judgeArena(placed, actors) {
  const faults = [];
  const now = actors.filter((a) => fighter(a) && inArena(a)).map((a) => ({ ...a, c: String(a.c).toLowerCase() }));
  if (now.length === 0) faults.push("no imp or zombieman stands in the arena");
  const starts = (a) => placed.filter((p) => p.c === a.c);
  const moved = now.filter((a) => starts(a).every((p) => Math.hypot(a.x - p.x, a.y - p.y) >= 16)).length;
  const wounded = now.filter((a) => starts(a).some((p) => a.health < p.health)).length;
  if (moved === 0) faults.push("no arena monster moved");
  if (wounded === 0) faults.push("no arena monster was wounded");
  return { faults, moved, wounded, count: now.length };
}

// [Doruk-Aksoy] Offline launches leave monsters out unless asked.
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 2);
  const faults = [];
  const { map } = buildLinePortalFarMap();
  const portal = lineIndexOf(map, PORTAL_ID), dest = lineIndexOf(map, DEST_ID);
  const row = ((await c.rpc("world.linestate", { first: portal, count: 1 }))?.lines || [])[0];
  if (row?.portal !== dest) faults.push(`line ${portal}'s portal leads to ${row?.portal}, not the arena's wall ${dest}`);
  const read = async () => (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];
  await cap.waitTics(c, 35 * 6);
  const arena = judgeArena(placedFighters(map), await read());
  faults.push(...arena.faults);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}`
    : `PASS ${label}: the portal leads to line ${dest}; of ${arena.count} arena monsters ${arena.moved} moved and ${arena.wounded} were wounded`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalfar", wad: buildLinePortalFarWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
