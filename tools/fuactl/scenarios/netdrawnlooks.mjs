// [MGOOOOOO] What a client draws of things that stand still is what one player alone sees of them: a player and a living monster whose pictures hang low lifted out of the floor, a dead one's not, a thing a state made BRIGHT, one a CLIENTSIDE script changed, a lamp and a light at a thing's foot; exit 0 when a client's picture of each is the offline engine's, and another player on a hurting floor takes its colour.
//
// usage:  node scenarios/netdrawnlooks.mjs [port] [--config level2|legacy|snap3]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax, boxStats, solidPNG } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addOffline } from "../src/netplay.mjs";
import { APROP } from "./netclientalpha.mjs";

const EYE = [64, 512], ROW = 384, FALLS = 10, CHANGED = 11, LIMIT = 6, TINTS = 15, STEP = 96;
// [MGOOOOOO] The row from the viewer's left to right, STEP apart; offline a second body is no player's own, so its floor doesn't colour it.
export const HURT = "another player on a hurting floor";
export const CELLS = [HURT, "another player hanging low", "a living monster hanging low", "a dead monster hanging low", "a thing made BRIGHT", "a thing a CLIENTSIDE script changed", "a lamp", "the floor under a light at a thing's foot"];
export const cellY = (k) => EYE[1] + STEP * ((CELLS.length - 1) / 2 - k);
// [MGOOOOOO] Where a cell lies in a picture w by h at the default 90 degrees: 40 units either side of its thing, from over its head to under the floor it stands on.
const wide = ({ w, h }) => (ROW - EYE[0]) * 1.5 * (w / h), middle = (img, k) => 0.5 + (EYE[1] - cellY(k)) / wide(img);
const about = (img, k, units, top, bottom) => [Math.max(0, middle(img, k) - units / wide(img)), top, Math.min(1, middle(img, k) + units / wide(img)), bottom];
export const cellBox = (img, k) => about(img, k, 40, 0.42, 0.63);
// [MGOOOOOO] How much greener than red the grey body in cell k is, 3 to 9 units over the floor.
export const greener = (img, k) => { const { r, g } = boxStats(img, about(img, k, 8, 0.58, 0.595)); return g - r; };

const DECORATE = [
  "ACTOR ZxHang 30520 { Monster Radius 16 Height 56 Health 100 States { Spawn: ZXHA A -1 | Stop } }",
  "ACTOR ZxFall 30521 { Monster Radius 16 Height 56 Health 100 States { Spawn: ZXST A -1 | Stop | Death: ZXDE A -1 | Stop } }",
  'ACTOR ZxGlow 30522 { Radius 16 Height 32 States { Spawn: ZXST A 35 | ZXST A -1 A_ChangeFlag("BRIGHT", TRUE) | Stop } }',
  "ACTOR ZxProp 30523 { Radius 16 Height 32 States { Spawn: ZXST A -1 | Stop } }",
  "ACTOR ZxLamp 30524 { Radius 16 Height 32 States { Spawn: ZXLA A -1 | Stop } }",
  "ACTOR ZxFoot 30525 { Radius 16 Height 32 States { Spawn: ZXLA B -1 | Stop } }",
  "ACTOR ZxBody : DoomPlayer { States { Spawn: ZXPB A -1 | Stop | See: ZXPB A 4 | Loop | Pain: ZXPB A 4 | Goto Spawn } }",
].join("\n").replaceAll(" | ", "\n");
const GLDEFS = "pointlight ZXLIT { color 0.1 1.0 0.1 size 48 offset 0 24 0 }\npointlight ZXFOOT { color 1.0 0.1 0.1 size 48 offset 0 0 0 attenuate 1 }\n"
  + "object ZxLamp { frame ZXLAA { light ZXLIT } }\nobject ZxFoot { frame ZXLAB { light ZXFOOT } }\n";
const MAPINFO = 'gameinfo { playerclasses = "ZxBody" }\n';
const setProp = (prop, v) => [PCD.PUSHNUMBER, CHANGED, PCD.PUSHNUMBER, prop, PCD.PUSHNUMBER, v, PCD.SETACTORPROPERTY];
const later = [PCD.PUSHNUMBER, 35, PCD.DELAY];

function buildMap(name, offline) {
  const m = new UdmfMap();
  const flats = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 };
  const room = m.room(0, 0, 768, 1024, flats, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(ROW - 40, cellY(0) - 40, ROW + 40, cellY(0) + 40, { ...flats, texturefloor: "ZXHURT", damageamount: 1, damageinterval: 32 }, room, () => ({}), () => ({}));
  // [MGOOOOOO] Offline, starts before the player's own leave bodies that are drawn as players.
  if (offline) for (const k of [0, 1]) m.thing({ x: ROW, y: cellY(k), angle: 180, type: 1 });
  m.thing({ x: EYE[0], y: EYE[1], angle: 0, type: 1 });
  if (!offline) for (const k of [0, 1]) m.thing({ x: ROW, y: cellY(k), angle: 180, type: 2 + k });
  for (const [k, type, id] of [[2, 30520, 0], [3, 30521, FALLS], [4, 30522, 0], [5, 30523, CHANGED], [6, 30524, 0], [7, 30525, 0]]) m.thing({ x: ROW, y: cellY(k), angle: 180, type, id });
  const behavior = acsScripts([
    { number: 1, type: SCRIPT.OPEN, code: [...later, ...callSpecial(SPECIAL.Thing_Damage, [FALLS, 1000, 0]), PCD.TERMINATE] },
    { number: 2, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE, code: [...later, ...setProp(APROP.ScaleX, 0x18000), ...setProp(30, 0x8000), PCD.TERMINATE] }]);
  return { name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior })) };
}

export function buildLooksPk3() {
  const square = (name, rgb, below) => ({ name: `sprites/${name}.png`, data: solidPNG(rgb, 32, { grab: [16, 32 - below] }) });
  return pk3([buildMap("MAP01", false), buildMap("MAP02", true), { name: "decorate.txt", data: DECORATE }, { name: "gldefs.txt", data: GLDEFS },
    { name: "mapinfo.txt", data: MAPINFO }, { name: "flats/ZXHURT.png", data: solidPNG([20, 200, 40], 64, { grab: null }) },
    square("ZXSTA0", [40, 160, 220], 0), square("ZXHAA0", [220, 160, 40], 14), square("ZXPBA0", [200, 200, 200], 8), square("ZXDEA0", [200, 60, 200], 8), square("ZXLAA0", [90, 90, 90], 0), square("ZXLAB0", [90, 90, 90], 0)]);
}

const BARE = "screenblocks 12; crosshair 0; r_drawplayersprites 0; con_notifytime 0";

export async function judgeNetplay(set, label) {
  const viewer = set.clients.find((m) => m.player === 0), alone = await addOffline(set, { args: ["+map", "MAP02"] }), out = tempDir("netdrawnlooks-");
  await cap.waitInLevel(alone.c);
  await Promise.all([viewer, alone].map((m) => cap.exec(m.c, BARE, { quietMs: 60 })));
  await Promise.all([viewer, alone].map((m) => cap.waitTics(m.c, 140)));
  const [seen, alike] = (await Promise.all([[viewer, "client"], [alone, "offline"]].map(async ([m, name]) => captureVulkan(m.c, path.join(out, `${name}.png`))))).map((f) => (f ? decodePNG(f) : null));
  if (process.env.ZX_CHANGES_LOG) console.log(out);
  if (!seen || !alike) return { lines: [`FAIL ${label}: a picture is missing`], failed: 1 };
  const lines = CELLS.map((name, k) => {
    const tint = name === HURT, off = tint ? greener(seen, k) : boxDiffMax(seen, alike, cellBox(seen, k));
    return `${(tint ? off >= TINTS : off < LIMIT) ? "PASS" : "FAIL"} ${label} ${name}: ${tint ? `legs ${off.toFixed(1)} greener than red (at least ${TINTS})` : `${off.toFixed(1)} off the offline picture (limit ${LIMIT})`}`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 3, observers: 0, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 3, observers: 0, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 3, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdrawnlooks", wad: buildLooksPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
