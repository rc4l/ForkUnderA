// [Doruk-Aksoy] The map's sectors, lines and vertices read from ACS (features/level-geometry), by fixtures/levelgeometry: exit 0 when points are told from the void, planes, 3D floors
// and polyobjects, a sector's walk, bounds and neighbours are its own, the nearest walls are the ones that stop a point or an actor, each sector a player gets to is told from the rest, and an actor reference works wherever a sector question or special takes an actor.
// With --uzdoom, a grid over real maps is held against UZDoom's Level.IsPointInLevel instead, and every monster of theirs stands in a sector a point there finds.
//
// usage:  node scenarios/levelgeometry.mjs [port] [--uzdoom]
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const fixture = () => fs.readFileSync(fileURLToPath(new URL("../fixtures/levelgeometry/geometry.o", import.meta.url)));
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const TELEPORT = 70;
const side = (texturemiddle) => ({ side: { texturemiddle } });

export function buildMap() {
  const m = new UdmfMap();
  const WALL_IDS = { west: 20, north: 22, east: 23, south: 24 };
  // [Doruk-Aksoy] The hall, whose north wall is a switch that teleports its user to the room only it leads to.
  const hall = m.room(0, 0, 1024, 1024, ROOM, (edge) => ({ ...side("STARTAN2"),
    line: { id: WALL_IDS[edge], ...(edge === "north" ? { special: TELEPORT, arg0: 9, playeruse: true } : {}) } }));
  // [Doruk-Aksoy] A pillar of void, walked the other way round so its walls face out.
  const corners = [[400, 400], [528, 400], [528, 528], [400, 528]];
  corners.forEach(([ax, ay], i) => { const [bx, by] = corners[(i + 1) % 4]; m.wall(ax, ay, bx, by, hall, { texturemiddle: "STARTAN2" }, { id: i === 3 ? 25 : 26 }); });
  const LEDGE_IDS = { west: 27, north: 29, east: 21, south: 28 };
  const none = () => ({});
  m.block(800, 800, 960, 960, { ...ROOM, heightfloor: 200, id: 2 }, hall, none, none, (edge) => ({ id: LEDGE_IDS[edge] }));
  m.block(540, 840, 620, 920, { ...ROOM, heightfloor: 200 }, hall);
  m.block(700, 100, 764, 164, { ...ROOM, heightfloor: 24 }, hall);
  m.block(448, 100, 512, 164, { ...ROOM, heightceiling: 0 }, hall);
  m.block(300, 100, 364, 164, { ...ROOM, heightceiling: 0, id: 5 }, hall);
  m.block(100, 780, 160, 860, ROOM, hall, none, none, () => ({ blocking: true }));
  m.block(140, 300, 200, 360, { ...ROOM, id: 6 }, hall);
  // [Doruk-Aksoy] A floor rising 1 in 2 eastward from 0 at x 700: -0.5x + z + 350 = 0, its normal made 1 long.
  const k = Math.hypot(0.5, 1);
  m.block(700, 268, 764, 332, { ...ROOM, id: 7, floorplane_a: -0.5 / k, floorplane_b: 0, floorplane_c: 1 / k, floorplane_d: 350 / k }, hall);
  // [Doruk-Aksoy] A closet that only teleports out, the room the hall teleports to, a room nothing leads to, and the 3D floor's control sector.
  m.room(2048, 0, 2304, 256, ROOM, (edge) => ({ ...side("STARTAN2"), line: edge === "west" ? { special: TELEPORT, arg0: 10, playeruse: true } : {} }));
  m.room(2048, 1024, 2304, 1280, ROOM, () => side("STARTAN2"));
  m.room(3000, 0, 3128, 128, { ...ROOM, id: 8 }, () => side("STARTAN2"));
  m.room(3000, 1000, 3064, 1064, { ...ROOM, heightfloor: 64, heightceiling: 80 }, (edge) => ({ ...side("STARTAN2"),
    line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: 6, arg1: 1, arg3: 255 } : {} }));
  m.thing({ x: 2176, y: 1152, angle: 0, type: THING.TeleportDest, id: 9 });
  m.thing({ x: 900, y: 500, angle: 0, type: THING.TeleportDest, id: 10 });
  // [Doruk-Aksoy] An 8 by 128 polyobject wall, drawn in a room of its own and put at (640, 700).
  const poly = m.room(4000, 0, 4256, 256, ROOM, () => side("STARTAN2"));
  const door = { texturemiddle: "BIGDOOR1" };
  m.wall(4124, 64, 4132, 64, poly, door, { special: SPECIAL.Polyobj_StartLine, arg0: 1 });
  m.wall(4132, 64, 4132, 192, poly, door);
  m.wall(4132, 192, 4124, 192, poly, door);
  m.wall(4124, 192, 4124, 64, poly, door);
  m.thing({ x: 4128, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: 640, y: 700, angle: 1, type: ENGINE_THING.PolySpawn });
  m.thing({ x: 780, y: 880, angle: 0, type: THING.ExplosiveBarrel, id: 40 });
  m.thing({ x: 732, y: 90, angle: 0, type: THING.ExplosiveBarrel, id: 41 });
  m.thing({ x: 256, y: 640, angle: 0, type: 1 });
  return m;
}

const LIBRARY = [{ name: "acs/geometry.o", data: null }, { name: "LOADACS.txt", data: "geometry\n" }];
const library = () => LIBRARY.map((f) => ({ ...f, data: f.data ?? fixture() }));

// [Doruk-Aksoy] `withMap` changes the map and `behavior` is its own scripts, as netlevelgeometry's player starts and START script are.
export function buildPk3({ withMap = () => {}, behavior = null } = {}) {
  const m = buildMap();
  withMap(m);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, ...library()]);
}

// [Doruk-Aksoy] What each script says, in order.
const states = (tag, state, climb, inplay) => [["state", tag * 10 + state], ["climb", tag * 1000 + climb], ["inplay", tag * 10 + inplay]];
export const WANT = {
  901: [["actorsector", 0], ["noactor", -1], ["hall", 0], ["ledge", 2], ["pillar", -1], ["outside", -1], ["between", -1], ["faraway", -1], ["onwall", 0],
    ["open", 1], ["void", 0], ["belowfloor", 2], ["aboveceiling", 3], ["in3dfloor", 4], ["over3dfloor", 1], ["inpolyobj", 5], ["slopelow", 0], ["slopehigh", 31],
    ["ceiling", 256]],
  902: [["lines", 4], ["vertices", 4], ["area", 25600], ["centre", 8800880], ["min", 8000800], ["max", 9600960], ["corner", 8000800], ["corner", 8000960],
    ["corner", 9600960], ["corner", 9600800], ["ends", 8], ["neighbour", 0], ["neighbours", -1], ["noline", -1], ["nosector", -1], ["length", 160], ["angle", 0xC000],
    ["secondid", -1], ["secondtag", -1]],
  903: [["nearwest", 20], ["tooshort", -1], ["nearpillar", 25], ["distance", 10], ["nearx", 400], ["neary", 464], ["front", 0], ["back", 1], ["ledgeline", -1],
    ["ledgewall", 27], ["ledgeany", 27], ["window", 0], ["windowonesided", -1], ["actorwall", 27], ["actorstep", 24], ["found", 2], ["found0", 20], ["found2", -1],
    ["fits", 1], ["touches", 1], ["inwall", 0], ["underledge", 0], ["overledge", 1], ["under3dfloor", 1], ["through3dfloor", 0], ["spots", 50], ["nospot", 0]],
  904: [...states(2, 2, 200, 0), ...states(5, 1, -1, 0), ...states(6, 2, 0, 1), ...states(7, 2, 0, 1), ...states(8, 0, -1, 0),
    ["highledge", 200], ["highledge60", 0], ["highledge200", 1], ["step", 24], ["shut", 1], ["windowed", 1], ["closet", 0], ["teleported", 2]],
  905: [["isref", 1], ["refledge", 2], ["refhall", 0], ["refwall", 20], ["handleof", 0], ["activator", 1], ["refcount", 10], ["reffloor", 200], ["refgone", -1],
    ["refgonewall", -1]],
};

// [Doruk-Aksoy] With the sector specials that take references, which only the machine that moves the actors runs.
export const WANT_ALONE = { ...WANT, 906: [["moved", 2000520], ["movedsector", 0], ["kept", 2], ["othersector", 20], ["destroyed", 1], ["spared", 20]] };

// [Doruk-Aksoy] The same on a map with scripts of its own, which may lower the tagged ledge and open the tagged shut sector.
export const WANT_SCRIPTED = { ...WANT, 904: [...states(2, 2, 0, 1), ...states(5, 2, 0, 1), ...WANT[904].slice(6)] };

// [Doruk-Aksoy] What is wrong with the scripts' output, by script number.
export function judge(logs, wanted = WANT) {
  return Object.entries(wanted).flatMap(([script, want]) => {
    const got = [...String(logs[script] ?? "").matchAll(/GEO (\w+) (-?\d+)/g)].map((m) => [m[1], Number(m[2])]);
    if (got.length !== want.length) return [`script ${script} said ${got.length} values, not ${want.length} (${String(logs[script]).trim().slice(0, 100)})`];
    return want.flatMap(([what, value], i) => (got[i][0] === what && got[i][1] === value ? [] : [`${script} ${what} is ${got[i].join(" ")}, not ${value}`]));
  });
}

const VALUES = Object.values(WANT_ALONE).reduce((n, v) => n + v.length, 0);
async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const logs = {};
  for (const n of Object.keys(WANT_ALONE)) logs[n] = await cap.exec(c, `puke ${n}`, { quietMs: 300 });
  const faults = judge(logs, WANT_ALONE);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${VALUES} values right: points in the open, the void, planes, a 3D floor and a polyobject, a sector's walk, bounds and neighbour, the walls that stop a point and an actor, spots that fit, the sectors a player gets to, and actors named by reference in all of it and in the sector specials`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Freedoom maps the grid is laid over, small and large.
export const GRID_MAPS = ["MAP01", "MAP07", "MAP15", "MAP29"];
const PROBE = `version "4.10"
class ZxGridProbe : StaticEventHandler
{
	override void WorldTick()
	{
		if (level.maptime != 10) return;
		int minx = 32767, miny = 32767, maxx = -32768, maxy = -32768;
		for (int v = 0; v < level.vertexes.Size(); v++)
		{
			int x = int(floor(level.vertexes[v].p.x)), y = int(floor(level.vertexes[v].p.y));
			minx = min(minx, x); maxx = max(maxx, x); miny = min(miny, y); maxy = max(maxy, y);
		}
		int stepx = (maxx - minx) / 60 + 1, stepy = (maxy - miny) / 60 + 1;
		for (int row = -1; row <= 60; row++)
		{
			String line = "";
			for (int column = -1; column <= 60; column++)
			{
				Vector2 p = (minx + column * stepx + 0.375, miny + row * stepy + 0.375);
				Sector s = level.PointInSector(p);
				line = line .. (level.IsPointInLevel((p, s.floorplane.ZatPoint(p) + 1)) ? "1" : "0");
			}
			Console.Printf("GRID %d %s", row, line);
		}
		Console.Printf("GRIDEND %d %d %d %d", minx, miny, stepx, stepy);
	}
}
`;

// [Doruk-Aksoy] A run's grid rows by number and its bounds.
export function readGrid(text) {
  const rows = new Map([...String(text).matchAll(/GRID (-?\d+) ([01]+)/g)].map((m) => [Number(m[1]), m[2]]));
  return { rows, bounds: /GRIDEND ([-\d ]+)/.exec(String(text))?.[1].trim() ?? null };
}

// [Doruk-Aksoy] The points where two grids differ, as "column,row ours theirs", or why they can't be compared.
export function compareGrids(ours, theirs) {
  if (ours.rows.size !== 62 || theirs.rows.size !== 62) return [`${ours.rows.size} rows against ${theirs.rows.size}, not 62`];
  if (ours.bounds !== theirs.bounds) return [`bounds ${ours.bounds} against ${theirs.bounds}`];
  return [...ours.rows].flatMap(([row, line]) => [...line].flatMap((ch, i) => (ch === theirs.rows.get(row)[i] ? [] : [`${i - 1},${row} ${ch} ${theirs.rows.get(row)[i]}`])));
}

export function uzdoomGrid(map, { dir = tempDir("levelgeometry-uz-"), run = runUzdoom } = {}) {
  const file = path.join(dir, "grid.pk3");
  fs.writeFileSync(file, pk3([{ name: "mapinfo.txt", data: 'GameInfo { AddEventHandlers = "ZxGridProbe" }\n' }, { name: "zscript.txt", data: PROBE }]));
  return readGrid(run({ pk3: file, map, chain: "wait 40;quit", dir: path.join(dir, "run"), timeoutMs: 60000 }));
}

async function judgeGrid(c, inst, label) {
  const map = label.split(" ")[0];
  await cap.waitTics(c, 10);
  const ours = readGrid(await cap.exec(c, "puke 910", { quietMs: 1500, maxMs: 15000, until: /GRIDEND/ }));
  const play = String(await cap.exec(c, "puke 911", { quietMs: 300 })).match(/PLAY .*lost (\d+)/);
  const faults = compareGrids(ours, uzdoomGrid(map));
  const open = [...ours.rows.values()].join("").replaceAll("0", "").length;
  if (!play) faults.push("script 911 said nothing");
  else if (play[1] !== "0") faults.push(`${play[1]} monsters stand where no sector is found`);
  return { line: faults.length ? `FAIL ${label}: ${faults.length} faults: ${faults.slice(0, 12).join("; ")} | ${play?.[0]}` : `PASS ${label}: ${ours.rows.size * 62} points as UZDoom's Level.IsPointInLevel has them, ${open} in the level | ${play[0]}`, failed: faults.length ? 1 : 0 };
}

const grid = process.argv.includes("--uzdoom");
const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
runScenarioIfMain(import.meta.url, () => (grid
  ? { name: "levelgeometry", wad: pk3(library()), maps: GRID_MAPS, sides: SIDES, judgeLaunch: judgeGrid }
  : { name: "levelgeometry", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
