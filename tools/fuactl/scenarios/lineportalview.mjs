// [Doruk-Aksoy] The player's own view through a teleport line portal: exit 0 when the frames drawn while they cross keep to the way they took, on one side of the portal or the other and turned and raised with them,
// and when the picture from just before the portal is the one from the same spot behind where it leads, down to a quarter unit away.
// A view drawn straight from where the tic began to where it ended passes through the map between the two.
//
// usage:  node scenarios/lineportalview.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, ACSF, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain, MUTE } from "../src/template.mjs";
import { decodePNG, boxDiff } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { recordViewTrace } from "../src/trace.mjs";
import * as cap from "../src/capture.mjs";

const FIX = 65536;
export const FAR_X = 4000, STEP = 12, START_X = 256, PORTAL_X = 512, ROUND_TICS = 32, RISE = 32;
// [Doruk-Aksoy] The middle of the lane, and where its far line stands: turned left, so the player comes out going north from y 128.
export const LANE_Y = 384, OUT = { x: FAR_X + 384, y: 128 };
// [Doruk-Aksoy] The picture map's far line faces on, so spots before the portal and behind it are the same way round.
export const SPOT_FAR_X = FAR_X + 128;
const NEAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const FAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 224 };
const WALL = (texture) => () => ({ side: { texturemiddle: texture } });

export function buildMap({ far, line, align = 0 }) {
  const m = new UdmfMap();
  const near = m.room(0, 0, 768, 768, NEAR_ROOM, WALL("STARTAN2"));
  m.opening(PORTAL_X, 512, PORTAL_X, 256, near, near, {}, {}, { special: SPECIAL.Line_SetPortal, id: 1, arg0: 2, arg1: 1, arg2: 1, arg3: align });
  const away = m.room(FAR_X, 0, FAR_X + 768, 768, { ...FAR_ROOM, ...far }, WALL("BRICK1"));
  m.opening(...line, away, away, {}, {}, { id: 2 });
  m.thing({ x: START_X, y: LANE_Y, angle: 0, type: 1 });
  return m;
}
export const crossMap = () => buildMap({ far: { heightfloor: RISE, heightceiling: 256 + RISE }, line: [FAR_X + 512, 128, FAR_X + 256, 128], align: 1 });
export function spotMap() {
  const m = buildMap({ far: {}, line: [SPOT_FAR_X, 256, SPOT_FAR_X, 512] });
  m.thing({ x: FAR_X + 420, y: 460, angle: 0, type: THING.TechPillar });
  m.thing({ x: FAR_X + 600, y: 300, angle: 0, type: THING.TechPillar });
  return m;
}

// [Doruk-Aksoy] Round after round, the player put back and walked east at STEP a tic until past the portal.
export function walkScript() {
  const s = new AcsScript();
  s.emit(PCD.DELAYDIRECT, 10).label("round");
  s.emit(PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, START_X * FIX, PCD.PUSHNUMBER, LANE_Y * FIX, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP);
  s.emit(PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORANGLE);
  for (let t = 0; t < Math.floor((PORTAL_X - START_X) / STEP) + 1; t++) s.emit(...callFunc(ACSF.SetActorVelocity, [0, STEP * FIX, 0, 0, 0, 0]), PCD.DROP, PCD.DELAYDIRECT, 1);
  s.emit(PCD.DELAYDIRECT, ROUND_TICS - Math.floor((PORTAL_X - START_X) / STEP) - 1);
  s.jump(PCD.GOTO, "round");
  return s.words();
}

export function buildViewWad() {
  return wad([...mapLumps("MAP01", crossMap(), { behavior: acsScripts([{ code: walkScript(), type: SCRIPT.ENTER, number: 1 }]) }), ...mapLumps("MAP02", spotMap())]);
}

const off = (a, b) => Math.min(Math.abs(a - b), 360 - Math.abs(a - b));
// [Doruk-Aksoy] Which side of the portal a view is drawn from, null for neither; `eye` is its height over the near floor, which the rise adds to past the portal. Put back, the player keeps the far side's height until the first step.
export function sideOf(v, eye) {
  if (Math.abs(v.viewx - START_X) <= STEP && Math.abs(v.viewy - LANE_Y) < 0.1 && off(v.yaw, 0) < 0.1) return "start";
  if (Math.abs(v.viewy - LANE_Y) < 0.1 && v.viewx > START_X - 1 && v.viewx < PORTAL_X + 0.1 && off(v.yaw, 0) < 0.1 && Math.abs(v.viewz - eye) < 0.5) return "near";
  if (Math.abs(v.viewx - OUT.x) < 0.1 && v.viewy > OUT.y - 0.1 && v.viewy < 768 && off(v.yaw, 90) < 0.1 && Math.abs(v.viewz - eye - RISE) < 0.5) return "far";
  return null;
}

// [Doruk-Aksoy] A view trace's frames, their yaw summed from each one's turn and counted from a frame half way to the portal, where the player faces east.
export function viewsOf(rows) {
  let yaw = 0;
  const views = rows.map((r) => ({ viewx: r.x, viewy: r.y, viewz: r.z, yaw: (yaw += r.deg) }));
  const east = views.find((v) => Math.abs(v.viewx - (START_X + PORTAL_X) / 2) < STEP)?.yaw ?? 0;
  return views.map((v) => ({ ...v, yaw: (((v.yaw - east) % 360) + 360) % 360 }));
}

// [Doruk-Aksoy] Where the player stands on the last tic before the portal and the first after it; only a view on its way through is drawn between those and the lines.
const LAST_X = START_X + STEP * Math.floor((PORTAL_X - START_X) / STEP), FIRST_Y = OUT.y + (LAST_X + STEP - PORTAL_X);
export const WANTED = 6;
export function judgeWay(views, eye) {
  const faults = [];
  const astray = views.filter((v) => !sideOf(v, eye));
  if (astray.length) faults.push(`${astray.length} of ${views.length} views off the way, one at (${astray[0].viewx.toFixed(1)}, ${astray[0].viewy.toFixed(1)}, ${astray[0].viewz.toFixed(1)}) facing ${astray[0].yaw.toFixed(1)}`);
  const into = views.filter((v) => sideOf(v, eye) === "near" && v.viewx > LAST_X + 0.3).length;
  const out = views.filter((v) => sideOf(v, eye) === "far" && v.viewy < FIRST_Y - 0.3).length;
  if (into < WANTED || out < WANTED) faults.push(`${into} views going in and ${out} coming out, not ${WANTED} of each: the view skips the crossing`);
  return faults;
}

export const SPOTS = [8, 2, 0.5, 0.25].flatMap((away) => [0, 30, -30].map((yaw) => ({ away, yaw })));
export const BOX = [0, 0, 1, 1], SAME = 1.5;
export function judgeSpots(diffs) {
  return SPOTS.flatMap(({ away, yaw }, i) => (diffs[i] === null ? [`no picture ${away} from the portal`] : diffs[i] > SAME ? [`${away} from the portal facing ${yaw}, the picture is ${diffs[i].toFixed(1)} off the far side's`] : []));
}

async function takeSpot(c, file, x, yaw) {
  await c.rpc("player.setpos", { x, y: LANE_Y, z: 0, angle: yaw, pitch: 0 });
  await cap.waitTics(c, 4);
  const taken = await captureVulkan(c, file);
  return taken ? decodePNG(taken) : null;
}

export async function judgeLaunch(c, inst, label, files = {}, { sampleMs = 12000 } = {}) {
  await cap.waitTics(c, 12);
  const dir = tempDir("lineportalview-"), eye = 41;
  const views = viewsOf(await recordViewTrace(c, { seconds: sampleMs / 1000, out: path.join(dir, "views.csv").replaceAll("\\", "/"), exec: cap.exec }));
  const faults = judgeWay(views, eye);
  await cap.exec(c, "map MAP02", { quietMs: 300 });
  await cap.waitInLevel(c, 30000);
  await cap.waitTics(c, 10);
  const diffs = [];
  for (const [i, { away, yaw }] of SPOTS.entries()) {
    const before = await takeSpot(c, path.join(dir, `near${i}.png`), PORTAL_X - away, yaw);
    const behind = await takeSpot(c, path.join(dir, `far${i}.png`), SPOT_FAR_X - away, yaw);
    diffs.push(before && behind ? boxDiff(before, behind, BOX, 1) : null);
  }
  if (process.env.FUACTL_KEEP) fs.cpSync(dir, process.env.FUACTL_KEEP, { recursive: true });
  faults.push(...judgeSpots(diffs));
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${views.length} views kept to the way through, and the pictures before the portal are ${Math.max(...diffs).toFixed(2)} off the far side's at most`}`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_cheats: 1, screenblocks: 12, r_drawplayersprites: 0, crosshair: 0, show_messages: 0, cl_viewbob: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalview", wad: buildViewWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
