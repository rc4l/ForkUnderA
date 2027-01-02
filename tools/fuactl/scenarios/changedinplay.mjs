// [MGOOOOOO] What a script or special can change about a level that is already drawn, one small room each: exit 0 when the picture after each change is the one fua_mesh_rebuild draws of the same moment, so nothing kept from the last bake shows.
// [MGOOOOOO] MAP01 changes things in view, MAP02 while the player stands in another room, MAP03 while the block or slab is moving.
//
// usage:  node scenarios/changedinplay.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { acsScripts, callSpecial, callFunc, PCD } from "../src/acs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

// [MGOOOOOO] Specials, p-codes and functions the shared tables do not name yet, numbered as the engine numbers them.
const S = { ...SPECIAL, Sector_SetTranslucent: 98, Sector_SetCeilingGlow: 278, Sector_SetCeilingScale: 188, Transfer_FloorLight: 210, Scroll_Texture_Both: 221 };
const CHANGECEILINGDIRECT = 68, SETLINESPECIAL = 99, SET_SECTOR_GLOW = 400, SET_FOG_DENSITY = 401;
const FRAC = 65536;
const TOP = 0, MID = 1, BOTTOM = 2;
const STRINGS = ["COMPBLUE", "FLAT14"];

const CELL = 768, ROOM_SIZE = 448, CELLS_A_ROW = 8;
const FLATS = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" }, STEP = { texturebottom: "STARTAN2", texturetop: "STARTAN2" };
const LEDGE = 48;

// [MGOOOOOO] The tags and line ids of case i: its room, its block, the room's north wall, the block's lines, its control sector and that sector's control line, and a sector far off whose light is borrowed.
export const idsOf = (i) => ({ room: 100 + i, block: 200 + i, north: 300 + i, edges: 400 + i, control: 500 + i, master: 600 + i, lender: 700 + i });

const texture = (id, side, part, s = 0) => [PCD.PUSHNUMBER, id, PCD.PUSHNUMBER, side, PCD.PUSHNUMBER, part, PCD.PUSHNUMBER, s, PCD.SETLINETEXTURE];
const glow = (tag, ceiling) => [...callFunc(SET_SECTOR_GLOW, [tag, ceiling, 255, 0, 0, 96]), PCD.DROP];
const density = (tag, v) => [...callFunc(SET_FOG_DENSITY, [tag, v]), PCD.DROP];
const lower = (tag, by) => callSpecial(S.Floor_LowerByValue, [tag, 8, by]);
const lowerSlab = (tag, by) => callSpecial(S.FloorAndCeiling_LowerByValue, [tag, 8, by]);

// [MGOOOOOO] Each change: its name, the room it needs, and the words of its script; `first` runs as the map starts.
export const CHANGES = [
  { name: "sector colour", kind: "plain", words: (t) => callSpecial(S.Sector_SetColor, [t.room, 255, 64, 64, 0]) },
  { name: "sector fade", kind: "plain", words: (t) => callSpecial(S.Sector_SetFade, [t.room, 0, 0, 200]) },
  { name: "fog density", kind: "plain", first: (t) => callSpecial(S.Sector_SetFade, [t.room, 0, 0, 200]), words: (t) => density(t.room, 255) },
  { name: "floor reflection", kind: "plain", words: (t) => callSpecial(S.Sector_SetPlaneReflection, [t.room, 160, 0]) },
  { name: "ceiling reflection", kind: "plain", words: (t) => callSpecial(S.Sector_SetPlaneReflection, [t.room, 0, 160]) },
  { name: "floor glow", kind: "plain", words: (t) => glow(t.room, 0) },
  { name: "ceiling glow", kind: "plain", words: (t) => callSpecial(S.Sector_SetCeilingGlow, [t.room, 96, 0, 255, 0]) },
  { name: "light", kind: "plain", words: (t) => callSpecial(S.Light_ChangeToValue, [t.room, 96]) },
  { name: "floor panning", kind: "plain", words: (t) => callSpecial(S.Sector_SetFloorPanning, [t.room, 24, 0, 24, 0]) },
  { name: "ceiling scale", kind: "plain", words: (t) => callSpecial(S.Sector_SetCeilingScale, [t.room, 3, 0, 3, 0]) },
  { name: "rotation", kind: "plain", words: (t) => callSpecial(S.Sector_SetRotation, [t.room, 45, 45]) },
  { name: "floor flat", kind: "plain", words: (t) => [PCD.CHANGEFLOORDIRECT, t.room, 1] },
  { name: "ceiling flat", kind: "plain", words: (t) => [CHANGECEILINGDIRECT, t.room, 1] },
  { name: "lower texture", kind: "plain", words: (t) => texture(t.edges, 1, BOTTOM) },
  { name: "wall texture", kind: "plain", words: (t) => texture(t.north, 0, MID) },
  { name: "wall scale", kind: "plain", words: (t) => callSpecial(S.Line_SetTextureScale, [t.north, 3 * FRAC, 3 * FRAC, 0, 2]) },
  { name: "wall scroller", kind: "plain", words: (t) => callSpecial(S.Scroll_Texture_Both, [t.north, 0, 0, 0, 256]) },
  { name: "block lowered", kind: "plain", words: (t) => lower(t.block, 40), tics: 60 },
  { name: "wall made a mirror", kind: "plain", words: (t) => [t.north, S.Line_Mirror, 0, 0, 0, 0, 0].flatMap((v) => [PCD.PUSHNUMBER, v]).concat(SETLINESPECIAL) },
  { name: "grate's translucency", kind: "grate", words: (t) => callSpecial(S.TranslucentLine, [t.edges, 40, 0]) },
  { name: "slab side texture", kind: "slab", words: (t) => texture(t.master, 0, MID) },
  { name: "slab side offset", kind: "slab", words: (t) => callSpecial(S.Line_SetTextureOffset, [t.master, 40 * FRAC, 0, 0, 2]) },
  { name: "slab side scale", kind: "slab", words: (t) => callSpecial(S.Line_SetTextureScale, [t.master, 3 * FRAC, 3 * FRAC, 0, 2]) },
  { name: "slab side scroller", kind: "slab", words: (t) => callSpecial(S.Scroll_Texture_Both, [t.master, 0, 0, 0, 256]) },
  { name: "slab top flat", kind: "slab", words: (t) => [CHANGECEILINGDIRECT, t.control, 1] },
  { name: "slab light", kind: "slab", words: (t) => callSpecial(S.Light_ChangeToValue, [t.control, 64]) },
  { name: "slab colour", kind: "slab", words: (t) => callSpecial(S.Sector_SetColor, [t.control, 255, 64, 64, 0]) },
  { name: "slab top panning", kind: "slab", words: (t) => callSpecial(S.Sector_SetCeilingPanning, [t.control, 24, 0, 24, 0]) },
  { name: "slab lowered", kind: "slab", words: (t) => lowerSlab(t.control, 20), tics: 40 },
  { name: "light of a sector with a slab", kind: "slab", words: (t) => callSpecial(S.Light_ChangeToValue, [t.block, 64]) },
  { name: "colour of a sector with a slab", kind: "slab", words: (t) => callSpecial(S.Sector_SetColor, [t.block, 255, 64, 64, 0]) },
  { name: "floor glow round a slab", kind: "slab", words: (t) => glow(t.room, 0) },
  { name: "borrowed floor light", kind: "borrowed", words: (t) => callSpecial(S.Light_ChangeToValue, [t.lender, 32]) },
  { name: "water level", kind: "pool", words: (t) => callSpecial(S.Floor_RaiseByValue, [t.control, 64, 24]), tics: 20 },
  { name: "water flat", kind: "pool", words: (t) => [PCD.CHANGEFLOORDIRECT, t.block, 1] },
  { name: "water light", kind: "pool", words: (t) => callSpecial(S.Light_ChangeToValue, [t.block, 48]) },
  { name: "water colour", kind: "pool", words: (t) => callSpecial(S.Sector_SetColor, [t.block, 255, 64, 64, 0]) },
  { name: "water panning", kind: "pool", words: (t) => callSpecial(S.Sector_SetFloorPanning, [t.block, 24, 0, 24, 0]) },
  { name: "light under water", kind: "dive", words: (t) => callSpecial(S.Light_ChangeToValue, [t.control, 48]) },
  { name: "colour under water", kind: "dive", words: (t) => callSpecial(S.Sector_SetColor, [t.control, 255, 64, 64, 0]) },
  { name: "flat under water", kind: "dive", words: (t) => [PCD.CHANGEFLOORDIRECT, t.control, 1] },
  { name: "surface seen from under water", kind: "dive", words: (t) => callSpecial(S.Floor_RaiseByValue, [t.control, 64, 24]), tics: 20 },
  { name: "polyobject wall texture", kind: "poly", words: (t) => texture(t.edges, 0, MID) },
  { name: "polyobject wall scroller", kind: "poly", words: (t) => callSpecial(S.Scroll_Texture_Both, [t.edges, 0, 0, 0, 256]) },
  { name: "light round a polyobject", kind: "poly", words: (t) => callSpecial(S.Light_ChangeToValue, [t.room, 96]) },
  { name: "glow round a polyobject", kind: "poly", words: (t) => glow(t.room, 0) },
  { name: "stacked ceiling's translucency", kind: "stack", words: (t) => callSpecial(S.Sector_SetTranslucent, [t.room, 1, 200, 0]) },
];

// [MGOOOOOO] The same changes while the block or the slab they touch is going down, `start` setting it off 20 tics earlier.
export const MOVING = [
  ...["sector colour", "sector fade", "floor glow", "ceiling glow", "light", "lower texture", "floor flat"].map((name) => ({ ...CHANGES.find((c) => c.name === name), start: (t) => lower(t.block, 60) })),
  { name: "block's own colour", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Sector_SetColor, [t.block, 255, 64, 64, 0]) },
  { name: "block's own glow", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => glow(t.block, 0) },
  { name: "block's own light", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Light_ChangeToValue, [t.block, 64]) },
  { name: "block's lower offset", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Line_SetTextureOffset, [t.edges, 40 * FRAC, 24 * FRAC, 1, 4]) },
  { name: "block's lower scale", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Line_SetTextureScale, [t.edges, 3 * FRAC, 3 * FRAC, 1, 4]) },
  { name: "block's lower scroller", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Scroll_Texture_Both, [t.edges, 0, 0, 0, 256]) },
  { name: "block's ceiling too", kind: "plain", start: (t) => lower(t.block, 60), words: (t) => callSpecial(S.Ceiling_LowerByValue, [t.block, 32, 64]) },
  ...["slab side texture", "slab side offset", "slab side scale", "slab side scroller", "slab top flat", "slab light", "slab colour", "light of a sector with a slab", "colour of a sector with a slab"]
    .map((name) => ({ ...CHANGES.find((c) => c.name === name), start: (t) => lowerSlab(t.control, 28) })),
];

const MAP_CHANGES = { MAP01: CHANGES, MAP02: CHANGES, MAP03: MOVING };

// [MGOOOOOO] The largest 16-pixel block's mean difference that still counts as the same picture, the share of a change's own size it may be, and the least size that shows a change was there to see.
export const SAME = 3, SHARE = 0.2, CHANGED = 1;
// [MGOOOOOO] The picture below the console's lines and above the status bar.
export const PICTURE_BOX = [0, 0.12, 1, 0.86];
export const cellOf = (i) => [(i % CELLS_A_ROW) * CELL, Math.floor(i / CELLS_A_ROW) * CELL];
// [MGOOOOOO] Standing on a ledge south of the block, looking a little down at it.
export const vantageOf = (i, kind = null) => { const [x, y] = cellOf(i); return kind === "dive" ? { x: x + ROOM_SIZE / 2, y: y + 240, z: -120, angle: 90, pitch: 0 } : { x: x + ROOM_SIZE / 2, y: y + 48, z: LEDGE, angle: 90, pitch: 8 }; };

function buildCell(m, i, kind) {
  const [x, y] = cellOf(i), t = idsOf(i);
  const slab = kind === "slab", dive = kind === "dive", pool = kind === "pool" || dive, grate = kind === "grate", stack = kind === "stack";
  const room = m.room(x, y, x + ROOM_SIZE, y + ROOM_SIZE, { ...FLATS, ...(stack ? { heightceiling: 128 } : {}), id: t.room }, (edge) => ({ side: WALL, line: edge === "north" ? { id: t.north } : {} }));
  m.block(x + 16, y + 16, x + ROOM_SIZE - 16, y + 96, { ...FLATS, ...(stack ? { heightceiling: 128 } : {}), heightfloor: LEDGE }, room, () => STEP, () => STEP);
  if (stack) {
    const ux = x + 20000;
    m.room(ux, y, ux + ROOM_SIZE, y + ROOM_SIZE, { ...FLATS, heightfloor: 128, heightceiling: 512, lightlevel: 255 }, () => ({ side: { texturemiddle: "COMPBLUE" } }));
    m.thing({ x: x + 40, y: y + 400, angle: 0, type: THING.LowerStackLookOnly, id: 900 + i });
    m.thing({ x: ux + 40, y: y + 400, angle: 0, type: THING.UpperStackLookOnly, id: 900 + i });
    return;
  }
  // [MGOOOOOO] A polyobject drawn far off and spawned in the middle of the room, its first line the one that names it.
  if (kind === "poly") {
    const px = 26000 + (i % CELLS_A_ROW) * 256, py = 4000 + Math.floor(i / CELLS_A_ROW) * 256;
    const holder = m.room(px, py, px + 192, py + 192, FLATS, () => ({ side: WALL }));
    const at = [[px + 64, py + 64], [px + 128, py + 64], [px + 128, py + 128], [px + 64, py + 128]];
    at.forEach(([ax, ay], k) => { const [bx, by] = at[(k + 1) % 4]; m.wall(ax, ay, bx, by, holder, { texturemiddle: "STARTAN2" }, k === 0 ? { id: t.edges, special: S.Polyobj_StartLine, arg0: 1 + i } : { id: t.edges }); });
    m.thing({ x: px + 96, y: py + 96, angle: 1 + i, type: ENGINE_THING.PolyAnchor });
    m.thing({ x: x + 224, y: y + 288, angle: 1 + i, type: ENGINE_THING.PolySpawn });
    return;
  }
  m.block(x + 128, y + 224, x + 320, y + 352, { ...FLATS, heightfloor: slab || grate ? 0 : dive ? -120 : pool ? -64 : 64, texturefloor: "FLAT1", id: t.block }, room,
    () => (grate ? { texturemiddle: "MIDGRATE" } : STEP), () => STEP, () => ({ id: t.edges }));
  // [MGOOOOOO] A closed room far off for whatever the block takes from another sector: its 3D floor, its water, or its floor's light.
  const far = (k, props, line, side = {}) => {
    const fx = 24000 + (i % CELLS_A_ROW) * 256 + k * 96, fy = Math.floor(i / CELLS_A_ROW) * 256;
    m.room(fx, fy, fx + 64, fy + 64, { ...FLATS, ...props }, (edge) => ({ side: { ...WALL, ...side }, line: edge === "south" ? line : {} }));
  };
  if (slab) far(0, { heightfloor: 28, heightceiling: 60, texturefloor: "FLOOR0_1", textureceiling: "FLOOR0_1", id: t.control }, { id: t.master, special: S.Sector_Set3DFloor, arg0: t.block, arg1: 1, arg2: 0, arg3: 255 }, { texturemiddle: "COMPUTE2" });
  if (pool) far(0, { heightfloor: -32, texturefloor: "FLOOR0_1", id: t.control }, { special: S.Transfer_Heights, arg0: t.block, arg1: 0 });
  if (kind === "borrowed") far(1, { id: t.lender }, { special: S.Transfer_FloorLight, arg0: t.block });
}

// [MGOOOOOO] A map with one room for each change, script 1 running every `first`, 2 + 2i a change's `start` and 3 + 2i the change; the player starts in room `at`.
export function mapOf(name, changes, at = 0) {
  const m = new UdmfMap();
  changes.forEach((c, i) => buildCell(m, i, c.kind));
  const v = vantageOf(at, changes[at].kind);
  m.thing({ x: v.x, y: v.y, angle: 90, type: 1 });
  const scripts = [{ code: [...changes.flatMap((c, i) => (c.first ? c.first(idsOf(i)) : [])), PCD.TERMINATE], open: true, number: 1 },
    ...changes.flatMap((c, i) => [...(c.start ? [{ code: [...c.start(idsOf(i)), PCD.TERMINATE], open: false, number: 2 + 2 * i }] : []),
      { code: [...c.words(idsOf(i)), PCD.TERMINATE], open: false, number: 3 + 2 * i }])];
  return mapLumps(name, m, { behavior: acsScripts(scripts, STRINGS) });
}

export const buildChangedInPlayWad = () => wad(Object.entries(MAP_CHANGES).flatMap(([name, changes]) => mapOf(name, changes)));

// [MGOOOOOO] The verdict: each change seen once the mesh was baked again (but for the moving ones, whose block changes the picture anyway), and the picture before that bake the same as after it, within a share of the change's own size.
export function judgeChanges(label, rows) {
  const lines = [];
  for (const { name, shown, stale, moving } of rows) {
    if (shown === null || stale === null) lines.push(`FAIL ${label}: ${name}: no capture`);
    else if (!moving && !(shown >= CHANGED)) lines.push(`FAIL ${label}: ${name}: the change shows nowhere even baked again (${shown.toFixed(1)}), so the test proves nothing`);
    else if (!(stale <= (moving ? SAME : Math.min(SAME, SHARE * shown)))) lines.push(`FAIL ${label}: ${name}: the picture kept the old look, ${stale.toFixed(1)} off the one baked again, of a change of ${shown.toFixed(1)}`);
  }
  return { line: lines.length ? lines.join("\n") : `PASS ${label}: all ${rows.length} changes show as the level baked again draws them`, failed: lines.length };
}

export async function judgeLaunch(c, inst, label) {
  const map = label.slice(0, 5), changes = MAP_CHANGES[map], away = map === "MAP02";
  const only = process.env.ZX_CHANGES ? new RegExp(process.env.ZX_CHANGES) : null;
  const outDir = tempDir(`changedinplay-${map}-`);
  const shot = async (name) => { const file = await captureVulkan(c, path.join(outDir, `${name}.png`)); return file ? decodePNG(file) : null; };
  const rebuild = async () => { await cap.exec(c, "fua_mesh_rebuild", { quietMs: 120, maxMs: 20000, until: /built from the map/ }); await cap.sleep(200); };
  await cap.exec(c, "cl_capfps 1");
  await cap.waitTics(c, 10);
  const rows = [];
  for (let i = 0; i < changes.length; i++) {
    const { name, start, tics = 8 } = changes[i];
    if (only && !only.test(name)) continue;
    await c.rpc("player.setpos", vantageOf(i, changes[i].kind));
    await cap.waitTics(c, 4);
    await rebuild();
    const before = await shot(`${i}-before`);
    if (away) { await c.rpc("player.setpos", vantageOf((i + 1) % changes.length, changes[(i + 1) % changes.length].kind)); await cap.waitTics(c, 4); }
    if (start) { await cap.send(c, `puke ${2 + 2 * i}`); await cap.waitTics(c, 20); }
    await cap.send(c, `puke ${3 + 2 * i}`);
    await cap.waitTics(c, tics);
    if (away) { await c.rpc("player.setpos", vantageOf(i, changes[i].kind)); await cap.waitTics(c, 4); }
    await c.rpc("sim.pause", {}).catch(() => {});
    await cap.sleep(200);
    const after = await shot(`${i}-after`);
    await rebuild();
    const rebaked = await shot(`${i}-rebaked`);
    await c.rpc("sim.resume", {}).catch(() => {});
    rows.push({ name, moving: Boolean(start), shown: before && rebaked ? boxDiffMax(before, rebaked, PICTURE_BOX) : null, stale: after && rebaked ? boxDiffMax(after, rebaked, PICTURE_BOX) : null });
    if (process.env.ZX_CHANGES_LOG) console.log(`${map} ${name}: shown ${rows.at(-1).shown?.toFixed(1)}, stale ${rows.at(-1).stale?.toFixed(1)}  ${outDir}`);
  }
  return judgeChanges(label, rows);
}

runScenarioIfMain(import.meta.url, () => ({ name: "changedinplay", wad: buildChangedInPlayWad(), maps: Object.keys(MAP_CHANGES), sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
