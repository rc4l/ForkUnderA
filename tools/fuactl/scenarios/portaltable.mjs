// [Doruk-Aksoy] features/portals' tables (world.portals): exit 0 when each way a map makes a portal lands in them as UZDoom's does — the
// *StackLookOnly pair, a Sector_SetPortal anchor and its copies, an EE plane, horizon and wall copy, Line_SetPortal and Line_QuickPortal
// lines, SkyPickers (one leaving a stack in place), an EE SkyCamCompat, the UDMF portal keys — and a save loads back the same tables.
// The build before had no tables: world.portals is unknown there.
//
// usage:  node scenarios/portaltable.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { acs0, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [Doruk-Aksoy] The table's numbers, as features/portals/computation/portals_compute.h gives UZDoom's.
export const PORTS = { SKYVIEWPOINT: 0, STACKEDSECTORTHING: 1, PORTAL: 2, LINKEDPORTAL: 3, PLANE: 4, HORIZON: 5 };
export const PORTSF_SKYFLATONLY = 1;
// [Doruk-Aksoy] What a teleport portal may do: show its far side, let things through and carry sound.
export const PORTF_TELEPORT = 7, PORTF_INTERACTIVE = 15;
export const PLANEF = { ADDITIVE: 4, NORENDER: 16, NOPASS: 32 };
export const STACK_DX = 4096;
export const LINE_STACK_DX = 4096;
export const TAG = { STACK: 20, COPY: 21, PLANE: 30, HORIZON: 31, EE_SKY: 80, EE_SKY2: 81 };
export const LINE_ID = { A: 50, B: 51, LONE: 52, QUICK: 60 };
export const PICKED_TID = 5;
export const EE_TID = 7;
// [Doruk-Aksoy] Script 2 removes the EE skybox and spawns another SkyCamCompat, which takes its freed slot for a room no wall copies.
export const SWAP_SCRIPT = 2;
const at = (k) => 8192 + 1024 * k;
const fx = (v) => v * 65536;

// [Doruk-Aksoy] One room per case, 1024 apart along x past the stack pair, each one's sector index kept by name.
export function buildPortalMap() {
  const m = new UdmfMap();
  const s = {}, l = {};
  const { lower, upper } = m.stackedRooms({ dx: STACK_DX });
  s.lower = lower;
  s.upper = upper;
  m.thing({ x: 256, y: 256, angle: 0, type: 1 });
  // [Doruk-Aksoy] Slot 4 is the reference room and 6-9 the hall, so the last room ends at x 26112, inside the map range.
  // [Doruk-Aksoy] A line-made stack: the anchor on A's west wall, the reference on B's, each at its wall's middle.
  s.anchor = m.sector({ ...ROOM, id: TAG.STACK });
  m.wall(at(0), 0, at(0), 512, s.anchor, WALL().side, { special: SPECIAL.Sector_SetPortal, arg0: TAG.STACK, arg1: 0, arg2: 1, arg3: 0, arg4: 128 });
  m.wall(at(0), 512, at(0) + 512, 512, s.anchor, WALL().side);
  m.wall(at(0) + 512, 512, at(0) + 512, 0, s.anchor, WALL().side);
  m.wall(at(0) + 512, 0, at(0), 0, s.anchor, WALL().side);
  // [Doruk-Aksoy] A SkyPicker for the ceiling only, which a stack must outlast.
  m.thing({ x: at(0) + 256, y: 256, angle: 0, type: THING.SkyPicker, arg0: PICKED_TID, arg1: 1 });
  s.reference = m.sector({ ...ROOM });
  m.wall(at(0) + LINE_STACK_DX, 0, at(0) + LINE_STACK_DX, 512, s.reference, WALL().side, { special: SPECIAL.Sector_SetPortal, arg0: TAG.STACK, arg1: 0, arg2: 1, arg3: 1 });
  m.wall(at(0) + LINE_STACK_DX, 512, at(0) + LINE_STACK_DX + 512, 512, s.reference, WALL().side);
  m.wall(at(0) + LINE_STACK_DX + 512, 512, at(0) + LINE_STACK_DX + 512, 0, s.reference, WALL().side);
  m.wall(at(0) + LINE_STACK_DX + 512, 0, at(0) + LINE_STACK_DX, 0, s.reference, WALL().side);
  // [Doruk-Aksoy] Copies: one to its own front sector, one by tag naming either plane (3).
  s.copyFront = m.room(at(1), 0, at(1) + 512, 512, ROOM, (e) => (e === "west"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: 0, arg1: 1, arg2: 1, arg3: TAG.STACK } } : WALL()));
  s.copyTagged = m.room(at(2), 0, at(2) + 512, 512, { ...ROOM, id: TAG.COPY }, (e) => (e === "west"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: TAG.COPY, arg1: 1, arg2: 3, arg3: TAG.STACK } } : WALL()));
  // [Doruk-Aksoy] An EE plane portal on a floor, its wall copy on the south wall, and a horizon on another room's ceiling.
  s.plane = m.sector({ ...ROOM, id: TAG.PLANE });
  m.wall(at(3), 0, at(3), 512, s.plane, WALL().side, { special: SPECIAL.Sector_SetPortal, arg0: TAG.PLANE, arg1: 3, arg2: 0 });
  m.wall(at(3), 512, at(3) + 512, 512, s.plane, WALL().side);
  m.wall(at(3) + 512, 512, at(3) + 512, 0, s.plane, WALL().side);
  l.wallCopy = m.wall(at(3) + 512, 0, at(3), 0, s.plane, WALL().side, { special: SPECIAL.Sector_SetPortal, arg0: 0, arg1: 5, arg2: 0, arg3: TAG.PLANE });
  s.horizon = m.room(at(5), 0, at(5) + 512, 512, { ...ROOM, id: TAG.HORIZON }, (e) => (e === "west"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: TAG.HORIZON, arg1: 4, arg2: 1 } } : WALL()));
  // [Doruk-Aksoy] Line portals on two-sided lines: A and B lead to each other, the lone one to nothing, and a Line_QuickPortal pair.
  const hall = m.room(at(6), 0, at(6) + 3072, 1024, ROOM, WALL);
  const portal = (x, arg0, arg1) => m.block(x, 256, x + 256, 768, ROOM, hall, () => ({}), () => ({}),
    (e) => (e === "west" ? { special: SPECIAL.Line_SetPortal, id: arg1, arg0, arg1, arg2: 1, arg3: 0 } : {}));
  portal(at(6) + 256, LINE_ID.B, LINE_ID.A);
  portal(at(6) + 768, LINE_ID.A, LINE_ID.B);
  portal(at(6) + 1280, 99, LINE_ID.LONE);
  const quick = (x) => m.block(x, 256, x + 256, 768, ROOM, hall, () => ({}), () => ({}),
    (e) => (e === "west" ? { special: SPECIAL.Line_QuickPortal, id: LINE_ID.QUICK, arg0: 0 } : {}));
  quick(at(6) + 1792);
  quick(at(6) + 2304);
  const westOf = (x) => m.lines.findIndex((ln) => m.vertices[ln.v1].x === x && m.vertices[ln.v2].x === x && m.vertices[ln.v1].y === 256);
  l.a = westOf(at(6) + 256);
  l.b = westOf(at(6) + 768);
  l.lone = westOf(at(6) + 1280);
  l.q1 = westOf(at(6) + 1792);
  l.q2 = westOf(at(6) + 2304);
  // [Doruk-Aksoy] Skyboxes: the default (tid 0), tid 5 for the pickers, and an EE SkyCamCompat whose room holds its Sector_SetPortal line.
  m.skyboxRoom(at(10), 0);
  m.room(at(11), 0, at(11) + 512, 512, ROOM, WALL);
  m.thing({ x: at(11) + 256, y: 256, height: 64, angle: 0, type: THING.SkyViewpoint, id: PICKED_TID });
  s.picked = m.room(at(12), 0, at(12) + 512, 512, { ...ROOM, textureceiling: "F_SKY1" }, WALL);
  m.thing({ x: at(12) + 256, y: 256, angle: 0, type: THING.SkyPicker, arg0: PICKED_TID });
  s.plain = m.room(at(13), 0, at(13) + 512, 512, { ...ROOM, textureceiling: "F_SKY1" }, WALL);
  m.thing({ x: at(13) + 256, y: 256, angle: 0, type: THING.SkyPicker, arg0: 0 });
  m.room(at(14), 0, at(14) + 512, 512, ROOM, (e) => (e === "west"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: TAG.EE_SKY, arg1: 2, arg2: 1 } } : WALL()));
  m.thing({ x: at(14) + 256, y: 256, height: 64, angle: 0, type: THING.SkyCamCompat, id: EE_TID });
  // [Doruk-Aksoy] The EE skybox's sector, with a wall copy of it on its south wall.
  s.eeSky = m.sector({ ...ROOM, id: TAG.EE_SKY });
  m.wall(at(15), 0, at(15), 512, s.eeSky, WALL().side);
  m.wall(at(15), 512, at(15) + 512, 512, s.eeSky, WALL().side);
  m.wall(at(15) + 512, 512, at(15) + 512, 0, s.eeSky, WALL().side);
  l.eeWallCopy = m.wall(at(15) + 512, 0, at(15), 0, s.eeSky, WALL().side, { special: SPECIAL.Sector_SetPortal, arg0: 0, arg1: 5, arg2: 0, arg3: TAG.EE_SKY });
  // [Doruk-Aksoy] The UDMF portal keys on one room's planes.
  s.keys = m.room(at(16), 0, at(16) + 512, 512, { ...ROOM, portal_floor_nopass: true, portal_ceil_norender: true, portal_ceil_overlaytype: "additive" }, WALL);
  // [Doruk-Aksoy] Where script 2's SkyCamCompat spawns: its setup line shows it on this room's own ceiling.
  s.eeSky2 = m.room(at(17), 0, at(17) + 512, 512, { ...ROOM, id: TAG.EE_SKY2 }, (e) => (e === "west"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: TAG.EE_SKY2, arg1: 2, arg2: 1 } } : WALL()));
  return { map: m, sectors: s, lines: l };
}

export const BEHAVIOR = acs0([...callSpecial(SPECIAL.Thing_Remove, [EE_TID]),
  ...callFunc(ACSF.SpawnForced, [0, fx(at(17) + 256), fx(256), fx(64), 0, 0]), PCD.DROP, PCD.TERMINATE], ["SkyCamCompat"], { open: false, number: SWAP_SCRIPT });

export function buildPortalWad() {
  return wad(mapLumps("MAP01", buildPortalMap().map, { behavior: BEHAVIOR }));
}

export const LAYOUT = (() => { const { sectors, lines } = buildPortalMap(); return { sectors, lines }; })();

// [Doruk-Aksoy] Everything the judge reads: the tables, each named sector's slots and its world.skybox row, each named line's portal fields.
export async function readTables(c) {
  const table = await c.rpc("world.portals", {});
  const planes = {}, skybox = {}, lineports = {};
  for (const [name, i] of Object.entries(LAYOUT.sectors)) {
    planes[name] = (await c.rpc("world.portals", { sector: i }))?.planes || null;
    skybox[name] = (await c.rpc("world.skybox", { sector: i }))?.sector || null;
  }
  for (const [name, i] of Object.entries(LAYOUT.lines)) lineports[name] = (await c.rpc("world.portals", { line: i }))?.lineportal || null;
  return { sector: table?.sector || [], line: table?.line || [], defaultSkybox: table?.sector?.[0]?.skybox ?? null, planes, skybox, lineports };
}

// [Doruk-Aksoy] What is wrong with a read of the tables against what each case makes.
export function judgeTables(t) {
  const faults = [];
  const slotOf = (name, plane) => t.planes[name]?.[plane];
  const row = (name, plane) => t.sector[slotOf(name, plane)];
  const expectRow = (what, name, plane, want) => {
    const r = row(name, plane);
    if (!r) return faults.push(`${what}: ${name}'s ${plane} names slot ${slotOf(name, plane)}, not a row`);
    for (const [k, v] of Object.entries(want)) if (r[k] !== v) faults.push(`${what}: ${k} ${JSON.stringify(r[k])}, not ${JSON.stringify(v)}`);
  };
  const S = LAYOUT.sectors;
  if (t.sector[0]?.skybox?.class !== "SkyViewpoint" || t.sector[0]?.skybox?.tid !== 0) faults.push(`slot 0 holds ${JSON.stringify(t.sector[0]?.skybox)}, not the tid 0 SkyViewpoint`);
  if (t.sector[1]?.skybox !== null) faults.push(`slot 1, the plain sky, holds ${JSON.stringify(t.sector[1]?.skybox)}`);
  expectRow("the lower stack thing's ceiling", "lower", "ceiling", { type: PORTS.STACKEDSECTORTHING, dx: STACK_DX, dy: 0, origin: S.lower, destination: S.upper });
  expectRow("the upper stack thing's floor", "upper", "floor", { type: PORTS.STACKEDSECTORTHING, dx: -STACK_DX, dy: 0, origin: S.upper, destination: S.lower });
  expectRow("the anchor's stack", "anchor", "ceiling", { type: PORTS.PORTAL, plane: 1, dx: LINE_STACK_DX, dy: 0, origin: S.anchor, destination: S.reference });
  for (const name of ["copyFront", "copyTagged"])
    if (slotOf(name, "ceiling") !== slotOf("anchor", "ceiling")) faults.push(`${name}'s ceiling names slot ${slotOf(name, "ceiling")}, not the anchor's ${slotOf("anchor", "ceiling")}`);
  for (const name of ["reference", "copyFront", "copyTagged", "anchor"])
    if (slotOf(name, "floor") !== 0) faults.push(`${name}'s floor names slot ${slotOf(name, "floor")}, not the default's`);
  expectRow("the EE plane", "plane", "floor", { type: PORTS.PLANE, origin: S.plane, destination: -1 });
  expectRow("the EE horizon", "horizon", "ceiling", { type: PORTS.HORIZON, origin: S.horizon, destination: -1 });
  if (t.lineports.wallCopy?.transferred !== slotOf("plane", "floor")) faults.push(`the wall copy holds slot ${t.lineports.wallCopy?.transferred}, not the plane's ${slotOf("plane", "floor")}`);
  const L = LAYOUT.lines;
  const linePortal = (name) => t.line[t.lineports[name]?.portal];
  const expectLine = (name, want) => {
    const r = linePortal(name);
    if (!r) return faults.push(`line ${name} has no portal (${JSON.stringify(t.lineports[name])})`);
    for (const [k, v] of Object.entries(want)) if (r[k] !== v) faults.push(`line ${name}'s portal: ${k} ${JSON.stringify(r[k])}, not ${JSON.stringify(v)}`);
  };
  // [Doruk-Aksoy] A teleport pair (Line_SetPortal type 1), and a linked one (Line_QuickPortal) whose ends share a hall, which UZDoom too makes a teleport; A and B both run north, so a crossing turns half way.
  expectLine("a", { origin: L.a, destination: L.b, type: 1, flags: PORTF_TELEPORT, defflags: PORTF_TELEPORT, angle: 180 });
  expectLine("b", { origin: L.b, destination: L.a, type: 1, flags: PORTF_TELEPORT, angle: 180 });
  expectLine("lone", { origin: L.lone, destination: -1, flags: 0 });
  expectLine("q1", { origin: L.q1, destination: L.q2, type: 1, flags: PORTF_INTERACTIVE });
  expectLine("q2", { origin: L.q2, destination: L.q1, type: 1, flags: PORTF_INTERACTIVE });
  expectRow("the picked skybox", "picked", "ceiling", { type: PORTS.SKYVIEWPOINT, flags: PORTSF_SKYFLATONLY });
  if (row("picked", "ceiling")?.skybox?.tid !== PICKED_TID) faults.push(`the picked ceiling shows ${JSON.stringify(row("picked", "ceiling")?.skybox)}, not tid ${PICKED_TID}`);
  if (slotOf("picked", "floor") !== slotOf("picked", "ceiling")) faults.push("the picked floor is not the ceiling's slot");
  if (t.skybox.picked?.ceiling?.tid !== PICKED_TID || t.skybox.picked?.noceiling !== 0) faults.push(`world.skybox reads the picked sector as ${JSON.stringify(t.skybox.picked)}`);
  if (slotOf("plain", "ceiling") !== 1 || slotOf("plain", "floor") !== 1) faults.push(`the plain-sky picker's planes name ${slotOf("plain", "floor")} and ${slotOf("plain", "ceiling")}, not 1`);
  if (t.skybox.plain?.ceiling !== null || t.skybox.plain?.noceiling !== 1 || t.skybox.plain?.nofloor !== 1) faults.push(`world.skybox reads the plain-sky sector as ${JSON.stringify(t.skybox.plain)}`);
  if (t.skybox.anchor?.ceiling !== null || t.skybox.anchor?.noceiling !== 0) faults.push(`world.skybox reads the stack's ceiling as ${JSON.stringify(t.skybox.anchor)}`);
  expectRow("the EE skybox", "eeSky", "ceiling", { type: PORTS.SKYVIEWPOINT, flags: 0 });
  if (row("eeSky", "ceiling")?.skybox?.class !== "SkyCamCompat") faults.push(`the EE skybox's ceiling shows ${JSON.stringify(row("eeSky", "ceiling")?.skybox)}, not the SkyCamCompat`);
  if (t.lineports.eeWallCopy?.transferred !== slotOf("eeSky", "ceiling")) faults.push(`the EE skybox's wall copy holds slot ${t.lineports.eeWallCopy?.transferred}, not the skybox's ${slotOf("eeSky", "ceiling")}`);
  const keys = t.planes.keys;
  if (!keys || keys.floorflags !== PLANEF.NOPASS || keys.ceilingflags !== (PLANEF.NORENDER | PLANEF.ADDITIVE))
    faults.push(`the UDMF keys' planes read ${JSON.stringify(keys)}, not floor ${PLANEF.NOPASS} and ceiling ${PLANEF.NORENDER | PLANEF.ADDITIVE}`);
  return faults;
}

// [Doruk-Aksoy] What is wrong after script 2: the new skybox in the freed slot, and no wall copy left naming it.
export function judgeSwap(before, t) {
  const faults = [];
  const freed = before.planes.eeSky?.ceiling;
  const taken = t.planes.eeSky2?.ceiling;
  if (taken !== freed || t.sector[taken]?.skybox?.class !== "SkyCamCompat") faults.push(`the new skybox took slot ${taken} (${JSON.stringify(t.sector[taken]?.skybox)}), not the freed ${freed}`);
  if (t.planes.eeSky?.ceiling !== 0) faults.push(`the removed skybox's sector names slot ${t.planes.eeSky?.ceiling}, not the default's`);
  if (t.lineports.eeWallCopy?.transferred !== 1) faults.push(`the removed skybox's wall copy names slot ${t.lineports.eeWallCopy?.transferred}, not the plain sky's 1`);
  return faults;
}

// [Doruk-Aksoy] Two reads of the tables differing, other than their tic.
export function tableChanges(before, after) {
  const strip = (t) => JSON.stringify({ ...t, tic: undefined });
  return strip(before) === strip(after) ? [] : ["the loaded save's tables differ from the saved game's"];
}

// [Doruk-Aksoy] The tables after a save and its load, held to the ones saved.
async function roundTrip(c, saved) {
  await cap.exec(c, "save fuactl_portaltable.zds", { quietMs: 300 });
  await cap.exec(c, "load fuactl_portaltable.zds", { quietMs: 400 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  return tableChanges(saved, await readTables(c));
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] Past the pickers' first tic.
  await cap.waitTics(c, 10);
  const first = await readTables(c);
  const faults = judgeTables(first);
  faults.push(...(await roundTrip(c, first)).map((f) => `at map start, ${f}`));
  await cap.exec(c, `puke ${SWAP_SCRIPT}`, { quietMs: 200 });
  await cap.waitTics(c, 2);
  const swapped = await readTables(c);
  faults.push(...judgeSwap(first, swapped));
  faults.push(...(await roundTrip(c, swapped)).map((f) => `after the swap, ${f}`));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: every portal form lands in the tables as UZDoom's, and a save loads them back`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "portaltable", wad: buildPortalWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
