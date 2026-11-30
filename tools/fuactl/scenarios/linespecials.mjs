// [Doruk-Aksoy] UZDoom's action specials 256 to 270 (features/line-specials) and the gap a floor or ceiling mover now stops short by: exit 0 when
// each special, run as a barrel's death special, leaves its tagged sector's floor and ceiling where UZDoom's leaves them, Generic_Floor's
// raise to the ceiling stopping its height short as in UZDoom. The build before ran none of them and ignored the gap.
//
// usage:  node scenarios/linespecials.mjs
//         node scenarios/linespecials.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same map's heights, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const SPEED = 64;
// [Doruk-Aksoy] Each case: the special and its arguments after the tag, and the tagged sector's floor, ceiling and floor flat to start with.
export const CASES = [
  { name: "Floor_LowerToHighestEE", special: 256, args: [SPEED, 0], floor: 96, ceil: 224 },
  { name: "Floor_RaiseToLowest", special: 257, args: [0, 0], floor: -64, ceil: 128 },
  { name: "Floor_LowerToLowestCeiling", special: 258, args: [SPEED, 0, 0, 0], floor: 288, ceil: 400 },
  { name: "Floor_RaiseToCeiling", special: 259, args: [SPEED, 0, 0, 16], floor: 0, ceil: 128 },
  { name: "Floor_ToCeilingInstant", special: 260, args: [0, 0, 24], floor: 0, ceil: 128 },
  { name: "Floor_LowerByTexture", special: 261, args: [SPEED, 0], floor: 96, ceil: 224 },
  { name: "Ceiling_RaiseToHighest", special: 262, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_ToHighestInstant", special: 263, args: [0, 0], floor: 0, ceil: 320 },
  { name: "Ceiling_LowerToNearest", special: 264, args: [SPEED, 0, 0], floor: 0, ceil: 320 },
  { name: "Ceiling_RaiseToLowest", special: 265, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_RaiseToHighestFloor", special: 266, args: [SPEED, 0], floor: -128, ceil: -64 },
  { name: "Ceiling_ToFloorInstant", special: 267, args: [0, 0, 32], floor: 0, ceil: 16 },
  { name: "Ceiling_RaiseByTexture", special: 268, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_LowerByTexture", special: 269, args: [SPEED, 0, 0], floor: 0, ceil: 320 },
  { name: "Stairs_BuildDownDoom", special: 270, args: [SPEED, 16, 0, 0], floor: 0, ceil: 128, flat: "FLAT14" },
  // [Doruk-Aksoy] Generic_Floor (tag, speed, height, target 5 the ceiling, flags 8 up): the height is the gap it stops short by.
  { name: "Generic_Floor to the ceiling, gap 20", special: 200, args: [SPEED, 20, 5, 8], floor: 0, ceil: 128 },
];
export const TAG = (i) => i + 1;
export const BARREL_TID = 50;
const RADIUS = { x0: 0, y0: 0, x1: 128 * CASES.length + 128, y1: 640 };
export const STRINGS = ["heights", " "];

// [Doruk-Aksoy] A room with each case's sector in a row, its edges textured for the by-texture specials, and a barrel carrying its special.
export function buildSpecialsMap() {
  const m = new UdmfMap();
  const room = m.room(RADIUS.x0, RADIUS.y0, RADIUS.x1, RADIUS.y1, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  const edge = () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" });
  CASES.forEach((c, i) => {
    const x = 96 + i * 128;
    m.block(x, 200, x + 96, 296, { heightfloor: c.floor, heightceiling: c.ceil, texturefloor: c.flat || "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TAG(i) },
      room, edge, edge);
    const a = [TAG(i), ...c.args, 0, 0, 0, 0].slice(0, 5);
    m.thing({ x: x + 48, y: 480, angle: 0, type: THING.ExplosiveBarrel, id: BARREL_TID, special: c.special, arg0: a[0], arg1: a[1], arg2: a[2], arg3: a[3], arg4: a[4] });
  });
  m.thing({ x: 48, y: 96, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] Script 1: Thing_Damage (119) on the barrels, which runs each one's special as it dies; then, once every mover stopped, each sector's heights.
const THING_DAMAGE = 119;
export function buildScript() {
  return [PCD.PUSHNUMBER, BARREL_TID, PCD.PUSHNUMBER, 1000, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 2, THING_DAMAGE, PCD.DELAYDIRECT, 105,
    PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
    ...CASES.flatMap((c, i) => [PCD.GETSECTORFLOORZ, PCD.GETSECTORCEILINGZ].flatMap((op) => [PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
      PCD.PUSHNUMBER, TAG(i), PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, op, PCD.PRINTNUMBER])),
    PCD.ENDLOG, PCD.TERMINATE];
}

export function buildSpecialsWad() {
  return wad(mapLumps("MAP01", buildSpecialsMap(), { behavior: acsScripts([{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }], STRINGS) }));
}

// [Doruk-Aksoy] Script 1's heights, [floor, ceiling] a case in whole units, or null.
export function parseHeights(log) {
  const m = /heights((?: -?\d+){2,})/.exec(String(log));
  if (!m) return null;
  const n = m[1].trim().split(" ").map((v) => Number(v) / 65536);
  return CASES.map((_, i) => [n[2 * i], n[2 * i + 1]]);
}

// [Doruk-Aksoy] Where UZDoom's GL leaves each sector, [floor, ceiling] (`--uzdoom`, 2026-11-30).
export const UZDOOM_HEIGHTS = [[0, 224], [-64, 128], [256, 400], [112, 128], [104, 128], [-32, 224], [0, 256], [0, 256], [0, 256], [0, 256], [-128, 0],
  [0, 32], [0, 288], [0, 192], [-16, 128], [108, 128]];

export function judgeHeights(got, want = UZDOOM_HEIGHTS) {
  if (!got) return ["script 1 logged no heights"];
  if (!want) return ["no UZDoom reference heights recorded"];
  return CASES.flatMap((c, i) => (got[i][0] === want[i][0] && got[i][1] === want[i][1]) ? []
    : [`${c.name} (${c.special}) left floor ${got[i][0]} ceiling ${got[i][1]}, not UZDoom's ${want[i][0]} ${want[i][1]}`]);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = judgeHeights(parseHeights(await cap.exec(c, "puke 1", { quietMs: 4500 })));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CASES.length} specials leave their sectors where UZDoom's do, the gap included`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

export const UZDOOM_CHAIN = "wait 35;puke 1;wait 140;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "linespecials-uzdoom-"));
  const file = path.join(dir, "linespecials.wad");
  fs.writeFileSync(file, buildSpecialsWad());
  const heights = parseHeights(runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl" }));
  console.log(`UZDoom: ${JSON.stringify(heights)} (${dir})`);
  process.exit(heights ? 0 : 1);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "linespecials", wad: buildSpecialsWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
