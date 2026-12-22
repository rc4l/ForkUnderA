// [Doruk-Aksoy] The view fog (features/view-fog, experimental) on one launch per API: exit 0 when each place it covers takes the fog colour past its end, keeps its own look short of its start, and draws nothing new with the fog off.
// [Doruk-Aksoy] Covered: walls by distance and curve, height by vscale, the HUD and weapon left alone, translucent, additive, bright, shaded and material sprites and a model, the sky and a skybox, a mirror, a camera texture, a stacked view, churn, fades, the centre modes and a savegame.
//
// usage:  node scenarios/viewfog.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, callFunc, callSpecial } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { resolveEngine, slashed } from "../src/launch.mjs";
import { decodePNG, boxStats, boxDiff, px } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";
import * as shot from "../src/shot.mjs";
import { solid } from "./hwshaderparity.mjs";

const FIX = 65536;
// [Doruk-Aksoy] The fog colour, far from every texture here, so a box that takes it can be nothing else.
export const FOG = [255, 0, 255];
const F = { set: 24150, churn: 24151, mode: 24152, clear: 24153, material: 24006 };
export const CURVES = { smooth: 0, linear: 1, exp: 2 };

// [Doruk-Aksoy] Each area's place in the map: the wall room (its north wall 300 from the eye, its ceiling 400 above it), the lanes of objects, the sky room, the mirror hall, the monitor and its camera's room, and the stacked rooms.
const WALL_X = 8192, LANES_X = 1024, SKY_X = 3072, MIRROR_X = 4096, MONITOR_X = 6000, CAMERA_X = 7000, STACK_DX = 12288;
const CAMERA_TID = 5, ACTOR_TID = 20, FAR_SPOT_TID = 22, MATERIAL_TID = 30;

const at = (x, y, angle = 90, pitch = 0) => ({ x, y, z: 0, angle, pitch });
export const VANTAGES = {
  wall: at(WALL_X + 256, 40),
  up: at(WALL_X + 256, 40, 90, -80),
  chase: at(WALL_X + 256, 150),
  sky: at(SKY_X + 256, 256, 90, -70),
  mirror: at(MIRROR_X + 100, 1900, 60),
  monitorNear: at(MONITOR_X + 256, 1100),
  monitorFar: at(MONITOR_X + 256, 150),
  stack: { x: STACK_DX + 256, y: 160, z: 128, angle: 90, pitch: 60 },
};

// [Doruk-Aksoy] One object per lane, each on its lane's middle line ahead of the eye: near ones 200 away, far ones 900 (a model's face nearer by half its depth).
export const LANES = [
  { name: "translucent", type: 20180, dist: 200 },
  { name: "addNear", type: 20181, dist: 200 },
  { name: "addFar", type: 20181, dist: 900 },
  { name: "bright", type: 20182, dist: 900 },
  { name: "model", type: 20183, dist: 900, face: 852 },
  { name: "shader", type: 20184, dist: 900 },
  { name: "material", type: 20185, dist: 900, tid: MATERIAL_TID },
];
const laneX = (i) => LANES_X + 128 + 256 * i;
LANES.forEach((l, i) => { VANTAGES[l.name] = at(laneX(i), 40); });

const actor = (name, num, frame, extra = "") => `Actor ${name} ${num}\n{\n  Radius 16\n  Height 64\n  +NOGRAVITY\n  +NOINTERACTION\n${extra}  States\n  {\n  Spawn:\n    ${frame}\n    Stop\n  }\n}\n`;
export const DECORATE = [
  actor("ZXFogTranslucent", 20180, "ZXTR A -1", "  RenderStyle Translucent\n  Alpha 0.5\n"),
  actor("ZXFogAdd", 20181, "ZXAD A -1", "  RenderStyle Add\n  Alpha 1.0\n"),
  actor("ZXFogBright", 20182, "ZXBR A -1 Bright", "  Scale 2.0\n"),
  actor("ZXFogModel", 20183, "ELEC A -1"),
  actor("ZXFogShaded", 20184, "ZXHS A -1", "  Scale 2.0\n"),
  actor("ZXFogMaterial", 20185, "ZXMT A -1", "  Scale 2.0\n"),
].join("\n");
const MODELDEF = "Model ZXFogModel\n{\n  Path \"models/\"\n  Model 0 \"cube.kvx\"\n  Scale 12.0 12.0 12.0\n  FrameIndex ELEC A 0 0\n}\n";
export const GLDEFS = `HardwareShader Sprite ZXHSA0 { Shader "shaders/cyan.fp" }
fua_Material "zxyellow" { Shader "shaders/yellow.fp" }
`;
const SHADERS = {
  cyan: "vec4 Process(vec4 color)\n{\n\treturn vec4(0.0, 1.0, 1.0, 1.0);\n}\n",
  yellow: "vec4 Process(vec4 color)\n{\n\treturn vec4(1.0, 1.0, 0.0, 1.0);\n}\n",
};
const ANIMDEFS = "cameratexture ZXCAM 256 128\n";

const mode = (vscale, centre, tid, curve) => [...callFunc(F.mode, [vscale, centre, tid, curve]), PCD.DROP];
// [Doruk-Aksoy] Closed scripts the judge pukes: each curve, vscale 0, churn on and off, the actor centre, moving and removing that actor.
export const SCRIPTS = [
  { code: [...callFunc(F.material, [MATERIAL_TID, 0]), PCD.DROP, PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE, PCD.TERMINATE] },
  { open: false, number: 10, code: [...mode(FIX, 0, 0, CURVES.smooth), PCD.TERMINATE] },
  { open: false, number: 11, code: [...mode(FIX, 0, 0, CURVES.linear), PCD.TERMINATE] },
  { open: false, number: 12, code: [...mode(FIX, 0, 0, CURVES.exp), PCD.TERMINATE] },
  { open: false, number: 13, code: [...mode(0, 0, 0, CURVES.smooth), PCD.TERMINATE] },
  { open: false, number: 14, code: [...callFunc(F.churn, [48 * FIX, 64 * FIX, FIX]), PCD.DROP, PCD.TERMINATE] },
  { open: false, number: 15, code: [...callFunc(F.churn, [0, 64 * FIX, 0]), PCD.DROP, PCD.TERMINATE] },
  { open: false, number: 16, code: [...mode(FIX, 2, ACTOR_TID, CURVES.linear), PCD.TERMINATE] },
  { open: false, number: 17, code: [...callSpecial(SPECIAL.Thing_Move, [ACTOR_TID, FAR_SPOT_TID, 1]), PCD.TERMINATE] },
  { open: false, number: 18, code: [...callSpecial(SPECIAL.Thing_Remove, [ACTOR_TID]), PCD.TERMINATE] },
  { open: false, number: 19, code: [...mode(FIX, 1, 0, CURVES.linear), PCD.TERMINATE] },
];
export const STRINGS = ["zxyellow", "ZXCAM"];

const GREY = [128, 128, 128];
const lit = (props) => ({ heightfloor: 0, texturefloor: "ZXFLAT", textureceiling: "ZXFLAT", lightlevel: 255, ...props });
const greyWalls = () => ({ side: { texturemiddle: "ZXGREY" } });

export function buildViewFogPk3() {
  const m = new UdmfMap();
  m.stackedRooms({ dx: STACK_DX });
  m.room(WALL_X, 0, WALL_X + 512, 340, lit({ heightceiling: 441 }), greyWalls);
  m.thing({ x: WALL_X + 256, y: 300, height: 0, type: THING.MapSpot, id: ACTOR_TID });
  m.thing({ x: WALL_X + 256, y: 20, height: 0, type: THING.MapSpot, id: FAR_SPOT_TID });
  m.room(LANES_X, 0, LANES_X + 256 * LANES.length, 1040, lit({ heightceiling: 512 }), greyWalls);
  LANES.forEach((l, i) => m.thing({ x: laneX(i), y: 40 + (l.dist === 200 ? 200 : 900), angle: 270, type: l.type, ...(l.tid ? { id: l.tid } : {}) }));
  m.room(SKY_X, 0, SKY_X + 512, 512, lit({ heightceiling: 256, textureceiling: "F_SKY1" }), greyWalls);
  m.room(MIRROR_X, 0, MIRROR_X + 1024, 2000, lit({ heightceiling: 256 }),
    (edge) => (edge === "north" ? { side: { texturemiddle: "ZXGREY" }, line: { special: SPECIAL.Line_Mirror } } : greyWalls()));
  m.room(MONITOR_X, 0, MONITOR_X + 512, 1200, lit({ heightceiling: 256 }), (edge) => (edge === "north" ? { side: { texturemiddle: "ZXCAM" } } : greyWalls()));
  m.room(CAMERA_X, 0, CAMERA_X + 512, 1100, lit({ heightceiling: 256 }), (edge) => ({ side: { texturemiddle: edge === "north" ? "ZXRED" : "ZXGREY" } }));
  m.thing({ x: CAMERA_X + 256, y: 50, height: 41, angle: 90, type: THING.MapSpot, id: CAMERA_TID });
  m.thing({ x: WALL_X + 256, y: 40, angle: 90, type: 1 });
  const sky = new UdmfMap();
  sky.skyboxRoom(4096, 0);
  sky.room(0, 0, 512, 512, lit({ heightceiling: 256, textureceiling: "F_SKY1" }), greyWalls);
  sky.thing({ x: 256, y: 256, angle: 90, type: 1 });
  const sprite = (rgb, size = 64) => solid(rgb, size, [size / 2, size]);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", sky)) },
    { name: "decorate.txt", data: DECORATE },
    { name: "modeldef.txt", data: MODELDEF },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "animdefs.txt", data: ANIMDEFS },
    ...Object.entries(SHADERS).map(([name, src]) => ({ name: `shaders/${name}.fp`, data: src })),
    { name: "textures/ZXGREY.png", data: solid(GREY) },
    { name: "textures/ZXRED.png", data: solid([255, 0, 0]) },
    { name: "flats/ZXFLAT.png", data: solid([96, 96, 96]) },
    { name: "sprites/ZXTRA0.png", data: sprite([255, 255, 255]) },
    { name: "sprites/ZXADA0.png", data: sprite([0, 64, 0]) },
    { name: "sprites/ZXBRA0.png", data: sprite([255, 0, 0]) },
    { name: "sprites/ZXHSA0.png", data: sprite([128, 128, 128]) },
    { name: "sprites/ZXMTA0.png", data: sprite([128, 128, 128]) },
    { name: "models/cube.kvx", data: kvxBox(8, 8, 8, { color: [63, 0, 0] }) },
  ]);
}

// [Doruk-Aksoy] Boxes at 1280x720: the screen's middle, the wall above the lanes' objects, a near sprite, a far one, the far model, the status bar, and the wall above a chase cam's player.
export const BOX = {
  middle: [0.48, 0.47, 0.52, 0.53],
  above: [0.47, 0.25, 0.53, 0.3],
  near: [0.48, 0.46, 0.52, 0.54],
  far: [0.49, 0.46, 0.51, 0.52],
  model: [0.49, 0.47, 0.51, 0.52],
  statusbar: [0, 0.9, 1, 1],
  chase: [0.45, 0.2, 0.55, 0.25],
};

// [Doruk-Aksoy] The fraction of fog at t of the way from start to end, as ComputeFogAmount gives it.
export function fogAmount(curve, t) {
  if (t <= 0) return 0;
  if (t >= 1) return 1;
  if (curve === CURVES.linear) return t;
  if (curve === CURVES.exp) return (1 - Math.pow(100, -t)) / 0.99;
  return t * t * (3 - 2 * t);
}

// [Doruk-Aksoy] Whether box statistics `s` are within `tol` of colour `rgb` on every channel.
export function near(s, rgb, tol) {
  return Math.abs(s.r - rgb[0]) <= tol && Math.abs(s.g - rgb[1]) <= tol && Math.abs(s.b - rgb[2]) <= tol;
}
// [Doruk-Aksoy] A gamma-encoded channel (0..255) in linear light (0..1) and back, as the fog shader's fuaFogLinear and fuaFogEncoded.
const toLinear = (v) => Math.pow(Math.max(v, 0) / 255, 2.2);
const toEncoded = (v) => 255 * Math.pow(Math.max(v, 0), 1 / 2.2);
// [Doruk-Aksoy] `from` mixed toward the fog colour by f in linear light.
export const mixed = (from, f) => [0, 1, 2].map((k) => toEncoded(toLinear(from[k]) + (toLinear(FOG[k]) - toLinear(from[k])) * f));
// [Doruk-Aksoy] The share of the fog on a channel the fog colour has none of (FOG's green), from that channel with and without the fog.
export const fogShareOf = (fogged, clear) => 1 - Math.pow(fogged / clear, 2.2);
export const rgbOf = (s) => [s.r, s.g, s.b];
const show = (rgb) => rgb.map((v) => v.toFixed(0)).join(",");

const channelGap = (p, q) => Math.max(Math.abs(p[0] - q[0]), Math.abs(p[1] - q[1]), Math.abs(p[2] - q[2]));
const channelSum = (p, q) => Math.abs(p[0] - q[0]) + Math.abs(p[1] - q[1]) + Math.abs(p[2] - q[2]);

// [Doruk-Aksoy] The pixels where frames a and b differ by more than `by` on some channel, as [x, y].
export function changedPixels(a, b, by = 24) {
  const out = [];
  for (let y = 0; y < a.h; y++) for (let x = 0; x < a.w; x++) if (channelGap(px(a, x, y), px(b, x, y)) > by) out.push([x, y]);
  return out;
}
// [Doruk-Aksoy] The mean per-channel difference of frames a and b over those pixels.
export function maskDiff(a, b, pixels) {
  let s = 0;
  for (const [x, y] of pixels) s += channelSum(px(a, x, y), px(b, x, y));
  return s / Math.max(pixels.length * 3, 1);
}

export async function judgeLaunch(c, inst, label) {
  const exe = slashed(resolveEngine());
  const dir = shot.sweepDirFor(exe);
  fs.mkdirSync(dir, { recursive: true });
  const tag = `viewfog_${label.replace(/\W+/g, "_")}`;
  const frames = {};
  const lines = [];
  let failed = 0;
  const check = (ok, text) => { lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`); if (!ok) failed++; };
  const run = (text) => cap.exec(c, text);
  const settle = async () => { await cap.waitTics(c, 3); await cap.sleep(200); };
  const fog = async (start, end, fade = 0) => { await run(`fua_viewfog_set 0xFF00FF ${start} ${end} ${fade}`); await settle(); };
  const clear = async () => { await run("fua_viewfog_clear"); await settle(); };
  const puke = async (n) => { await run(`puke ${n}`); await settle(); };
  const snap = async (name) => {
    const file = await shot.captureVulkan(c, path.posix.join(dir, `${tag}_${name}.png`));
    frames[name] = file ? decodePNG(file) : null;
    if (!frames[name]) throw new Error(`capture ${name} came back empty`);
    return frames[name];
  };
  const stats = (name, box) => boxStats(frames[name], box);
  const isFog = (name, box, what, tol = 4) => { const s = stats(name, box); check(near(s, FOG, tol), `${what}: ${show(rgbOf(s))} against the fog's ${show(FOG)}`); };
  const same = (a, b, box, what, ceiling = 0.5) => { const d = boxDiff(frames[a], frames[b], box, 4); check(d <= ceiling, `${what}: mean|d| ${d.toFixed(2)} (ceiling ${ceiling})`); };
  const differs = (a, b, box, what, floor = 10) => { const d = boxDiff(frames[a], frames[b], box, 4); check(d >= floor, `${what}: mean|d| ${d.toFixed(2)} (floor ${floor})`); };

  for (const command of ["show_messages 0", "crosshair 0", "r_drawplayersprites 0", "screenblocks 12"]) await run(command);

  // [Doruk-Aksoy] 1, 13, 16: the wall 300 away untouched short of start, the fog colour past end, each curve's share between, and nothing left once cleared.
  await shot.moveTo(c, VANTAGES.wall);
  await snap("off");
  await fog(400, 500);
  await snap("short");
  same("off", "short", [0, 0, 1, 1], "a wall short of start is untouched");
  await fog(128, 256);
  await snap("past");
  isFog("past", BOX.middle, "a wall past end is the fog colour");
  const g0 = stats("off", BOX.middle);
  for (const [curveName, curve] of Object.entries(CURVES)) {
    await puke(10 + curve);
    let last = -1;
    for (const t of [0.25, 0.5, 0.75]) {
      const start = 300 - t * 200;
      await fog(start, start + 200);
      await snap(`${curveName}_${t}`);
      const got = fogShareOf(stats(`${curveName}_${t}`, BOX.middle).g, g0.g), want = fogAmount(curve, t);
      check(Math.abs(got - want) <= 0.04 && got > last, `${curveName} at ${t} of the way: ${got.toFixed(3)}, want ${want.toFixed(3)}`);
      last = got;
    }
  }
  await puke(10);
  await clear();
  await snap("cleared");
  same("off", "cleared", [0, 0, 1, 1], "the fog cleared draws as before it was set", 0);

  // [Doruk-Aksoy] 14: a ceiling 400 above is the fog colour with vscale 1 and untouched with 0, while the wall 300 away stays the fog colour.
  await shot.moveTo(c, VANTAGES.up);
  await snap("upOff");
  await fog(128, 256);
  await snap("up1");
  isFog("up1", BOX.middle, "the ceiling above with vscale 1");
  await puke(13);
  await fog(128, 256);
  await snap("up0");
  same("upOff", "up0", BOX.middle, "the ceiling above with vscale 0");
  await shot.moveTo(c, VANTAGES.wall);
  await snap("wallV0");
  isFog("wallV0", BOX.middle, "the wall across the floor with vscale 0");
  await puke(10);
  await clear();

  // [Doruk-Aksoy] 8: the status bar, the weapon and the crosshair drawn as with no fog.
  for (const command of ["screenblocks 10", "r_drawplayersprites 1", "crosshair 1"]) await run(command);
  await settle();
  await snap("hudOff");
  for (const command of ["r_drawplayersprites 0", "crosshair 0"]) await run(command);
  await settle();
  await snap("hudBare");
  for (const command of ["r_drawplayersprites 1", "crosshair 1"]) await run(command);
  await fog(128, 256);
  await snap("hudFog");
  same("hudOff", "hudFog", BOX.statusbar, "the status bar");
  const overlay = changedPixels(frames.hudOff, frames.hudBare);
  const d = maskDiff(frames.hudOff, frames.hudFog, overlay);
  check(overlay.length > 500 && d <= 3, `the weapon and crosshair (${overlay.length} pixels): mean|d| ${d.toFixed(2)} (ceiling 3)`);
  for (const command of ["screenblocks 12", "r_drawplayersprites 0", "crosshair 0"]) await run(command);
  await clear();

  // [Doruk-Aksoy] 2, 3, 4, 9: each lane's object without fog, with the fog past the far ones (400 to 800), and halfway along a linear fog to 1800.
  for (const lane of LANES) {
    await shot.moveTo(c, VANTAGES[lane.name]);
    await snap(`${lane.name}Off`);
    await fog(400, 800);
    await snap(`${lane.name}Past`);
    await puke(11);
    await fog(0, 1800);
    await snap(`${lane.name}Half`);
    await puke(10);
    await clear();
  }
  const wallOff = rgbOf(stats("translucentOff", BOX.above));
  isFog("translucentPast", BOX.above, "the far wall behind the lanes");
  {
    const off = rgbOf(stats("translucentOff", BOX.near)), got = rgbOf(stats("translucentPast", BOX.near));
    const want = off.map((v, k) => v + 0.5 * (FOG[k] - wallOff[k]));
    check(near(stats("translucentPast", BOX.near), want, 8), `a near translucent sprite over the fogged wall: ${show(got)}, want ${show(want)}`);
  }
  {
    const off = rgbOf(stats("addNearOff", BOX.near)), got = rgbOf(stats("addNearPast", BOX.near));
    const want = off.map((v, k) => Math.min(255, v - wallOff[k] + FOG[k]));
    check(near(stats("addNearPast", BOX.near), want, 8), `a near additive sprite over the fogged wall: ${show(got)}, want ${show(want)}`);
  }
  for (const lane of LANES.filter((l) => l.dist === 900)) {
    const box = lane.name === "model" ? BOX.model : BOX.far;
    isFog(`${lane.name}Past`, box, `${lane.name} past end`);
    if (lane.name === "addFar") continue;
    differs(`${lane.name}Off`, "translucentOff", box, `${lane.name} is drawn`);
    const off = rgbOf(stats(`${lane.name}Off`, box)), want = mixed(off, (lane.face || lane.dist) / 1800);
    check(near(stats(`${lane.name}Half`, box), want, 10), `${lane.name} halfway: ${show(rgbOf(stats(`${lane.name}Half`, box)))}, want ${show(want)}`);
  }

  // [Doruk-Aksoy] 5: the sky past any end is the fog colour.
  await shot.moveTo(c, VANTAGES.sky);
  await snap("skyOff");
  await fog(128, 256);
  await snap("skyFog");
  isFog("skyFog", BOX.middle, "the sky");
  differs("skyOff", "skyFog", BOX.middle, "the sky without fog is not the fog colour");
  await clear();

  // [Doruk-Aksoy] 6: a mirror 100 away showing the far walls along its reflected path, with its glass's sheen (r_mirror_envmap) off; with it on, the sheen, short of start, adds what it adds without fog.
  await shot.moveTo(c, VANTAGES.mirror);
  await snap("mirrorOff");
  await run("r_mirror_envmap 0");
  await settle();
  await snap("mirrorOffBare");
  await fog(400, 800);
  await snap("mirrorFogBare");
  isFog("mirrorFogBare", BOX.middle, "the far walls in a mirror short of start");
  await run("r_mirror_envmap 1");
  await settle();
  await snap("mirrorFog");
  {
    const sheen = (a, b) => [0, 1, 2].map((k) => rgbOf(stats(a, BOX.middle))[k] - rgbOf(stats(b, BOX.middle))[k]);
    const off = sheen("mirrorOff", "mirrorOffBare"), on = sheen("mirrorFog", "mirrorFogBare");
    // [Doruk-Aksoy] Red and blue are full under the fog, so the sheen is judged by its green.
    check(off[1] > 5 && Math.abs(on[1] - off[1]) <= 3, `a near mirror's sheen is unfogged: +${show(on)} over the fog, +${show(off)} without it`);
  }
  await clear();

  // [Doruk-Aksoy] 7: a monitor 100 away shows its camera's far wall as with no fog, so the camera's pass has none; from 1050 away it is the fog colour.
  await shot.moveTo(c, VANTAGES.monitorNear);
  await snap("monitorOff");
  await fog(400, 800);
  await snap("monitorFog");
  same("monitorOff", "monitorFog", BOX.middle, "a near monitor's picture", 1);
  await shot.moveTo(c, VANTAGES.monitorFar);
  await snap("monitorFarFog");
  isFog("monitorFarFog", BOX.middle, "a far monitor");
  await clear();

  // [Doruk-Aksoy] Stacked rooms: the lower room seen through the upper floor is fogged as one space.
  await shot.moveTo(c, VANTAGES.stack);
  await snap("stackOff");
  await fog(16, 100);
  await snap("stackFog");
  isFog("stackFog", BOX.middle, "the lower room through a stacked floor");
  await clear();

  // [Doruk-Aksoy] 10: churn moves the fog's edge over time and holds it with time paused.
  await shot.moveTo(c, VANTAGES.wall);
  await puke(14);
  await puke(11);
  await fog(200, 400);
  await snap("churn0");
  await cap.sleep(600);
  await snap("churn1");
  differs("churn0", "churn1", [0, 0, 1, 1], "churn moves with time", 1);
  await c.rpc("sim.pause", {});
  await cap.sleep(300);
  await snap("churnPaused0");
  await cap.sleep(600);
  await snap("churnPaused1");
  same("churnPaused0", "churnPaused1", [0, 0, 1, 1], "churn holds while time is paused", 0.2);
  // [Doruk-Aksoy] Turned 16 pixels' worth with time paused, the churned wall moves with the wall: the turned frame's box matches the first frame's box 16 pixels over.
  await shot.standAt(c, { ...VANTAGES.wall, angle: 90 + (Math.atan(16 / 482) * 180) / Math.PI });
  await cap.sleep(400);
  await snap("churnTurned");
  {
    const box = [0.3, 0.3, 0.7, 0.7], a = frames.churnPaused0, b = frames.churnTurned;
    const inPlace = shiftDiff(a, b, 0, box), moved = shiftDiff(a, b, 16, box);
    check(moved < inPlace / 2, `churn stays on the wall as the view turns: ${moved.toFixed(2)} following the wall, ${inPlace.toFixed(2)} in place`);
  }
  await c.rpc("sim.resume", {});
  await shot.moveTo(c, VANTAGES.wall);
  await puke(15);
  await puke(10);
  await clear();

  // [Doruk-Aksoy] 11: a roll-in and a clear over 20 tics, stepped with time paused, land on their values at tic 20; eased in log space, the wall 300 away is partly fogged at tic 18 of the roll-in and tic 2 of the clear.
  await snap("fadeBase");
  await c.rpc("sim.pause", {});
  await run("fua_viewfog_set 0xFF00FF 128 256 20");
  const stepTo = async (n, name) => { await shot.stepPausedTics(c, n); await cap.sleep(shot.STEP_SETTLE_MS); await snap(name); };
  for (const [n, name] of [[10, "rollIn10"], [8, "rollIn18"], [2, "rollIn20"]]) await stepTo(n, name);
  same("rollIn10", "fadeBase", BOX.middle, "halfway through the roll-in the fog is still past the wall", 1);
  differs("rollIn18", "fadeBase", BOX.middle, "the roll-in reaches the wall near its end", 5);
  differs("rollIn18", "past", BOX.middle, "and has not landed yet", 5);
  same("rollIn20", "past", BOX.middle, "the roll-in lands at tic 20", 1);
  await run("fua_viewfog_clear 20");
  for (const [n, name] of [[2, "clearOut2"], [18, "clearOut20"]]) await stepTo(n, name);
  differs("clearOut2", "fadeBase", BOX.middle, "the clear starts from the fog", 5);
  differs("clearOut2", "past", BOX.middle, "and leaves at once", 5);
  same("clearOut20", "fadeBase", [0, 0, 1, 1], "the clear lands on no fog at tic 20", 0);
  // [Doruk-Aksoy] 11, FUA_FOG_FADE_THIN: a thin fade and a thin clear over 20 tics keep their distances and move the fog's share evenly, so the wall is half fogged at tic 10 of each.
  const halfway = (name, what) => {
    const share = fogShareOf(stats(name, BOX.middle).g, stats("fadeBase", BOX.middle).g);
    check(Math.abs(share - 0.5) <= 0.1, `${what}: ${share.toFixed(2)} of the way to the fog, want 0.50`);
  };
  await run("fua_viewfog_set 0xFF00FF 128 256 20 1");
  for (const [n, name] of [[10, "thinIn10"], [10, "thinIn20"]]) await stepTo(n, name);
  halfway("thinIn10", "halfway through a thin fade the wall is half fogged");
  same("thinIn20", "past", BOX.middle, "the thin fade lands at tic 20", 1);
  await run("fua_viewfog_clear 20 1");
  for (const [n, name] of [[10, "thinOut10"], [10, "thinOut20"]]) await stepTo(n, name);
  halfway("thinOut10", "halfway through a thin clear the wall is half fogged");
  same("thinOut20", "fadeBase", [0, 0, 1, 1], "the thin clear lands on no fog at tic 20", 0);
  await c.rpc("sim.resume", {});

  // [Doruk-Aksoy] 15: a chase cam with VIEW measures from the camera, with PLAYER from the player.
  await shot.moveTo(c, VANTAGES.chase);
  await run("chase");
  await settle();
  await cap.sleep(400);
  await snap("chaseOff");
  await puke(11);
  await fog(230, 290);
  await snap("chaseView");
  isFog("chaseView", BOX.chase, "a chase cam's wall with the VIEW centre");
  await puke(19);
  await fog(230, 290);
  await snap("chasePlayer");
  same("chaseOff", "chasePlayer", BOX.chase, "a chase cam's wall with the PLAYER centre", 1);
  await run("chase");
  await puke(10);
  await clear();

  // [Doruk-Aksoy] 15: the ACTOR centre follows its actor and falls back to the player, with one note, once the actor is gone.
  await shot.moveTo(c, VANTAGES.wall);
  await puke(16);
  await fog(100, 200);
  await snap("actorNear");
  same("off", "actorNear", BOX.middle, "the wall beside the centre actor", 1);
  await puke(17);
  await cap.sleep(300);
  await snap("actorMoved");
  isFog("actorMoved", BOX.middle, "the wall once the centre actor moved away");
  await puke(18);
  await fog(310, 400);
  await cap.sleep(300);
  await snap("actorGone");
  same("off", "actorGone", BOX.middle, "the wall measured from the player once the actor is gone", 1);
  const notes = (fs.readFileSync(inst.log, "latin1").match(/no actor with tid 20/g) || []).length;
  check(notes === 1, `the missing actor is noted once: ${notes} notes`);
  await puke(10);

  // [Doruk-Aksoy] 12: a savegame keeps the fog.
  await fog(128, 256);
  await run("save zxviewfog");
  await cap.sleep(500);
  await clear();
  await run("load zxviewfog");
  await cap.sleep(1500);
  await shot.moveTo(c, VANTAGES.wall);
  await snap("loaded");
  isFog("loaded", BOX.middle, "the fog after loading a savegame");
  await clear();

  // [Doruk-Aksoy] The SPIR-V optimizer flipped mid-session drops every pipeline, and the fog comes back with them, halfway along included.
  await run("toggle fua_dg_spirv_optimize");
  await cap.sleep(3000);
  await shot.moveTo(c, VANTAGES.wall);
  await fog(128, 256);
  await snap("flipped");
  isFog("flipped", BOX.middle, "the fog after the SPIR-V optimizer flipped");
  await puke(11);
  await fog(200, 400);
  await snap("flippedHalf");
  {
    const want = mixed(rgbOf(stats("off", BOX.middle)), 0.5);
    check(near(stats("flippedHalf", BOX.middle), want, 4), `halfway after the flip: ${show(rgbOf(stats("flippedHalf", BOX.middle)))}, want ${show(want)}`);
  }
  await puke(10);
  await run("toggle fua_dg_spirv_optimize");
  await clear();

  // [Doruk-Aksoy] 5: a skybox is the fog colour too.
  await run("map MAP02");
  await cap.sleep(1500);
  await shot.moveTo(c, VANTAGES.sky);
  await snap("skyboxOff");
  await fog(128, 256);
  await snap("skyboxFog");
  isFog("skyboxFog", BOX.middle, "a skybox");
  differs("skyboxOff", "skyboxFog", BOX.middle, "a skybox without fog is not the fog colour");
  await clear();

  return { line: lines.join("\n"), failed };
}

// [Doruk-Aksoy] Mean per-channel difference between frame a's box and frame b's box `dx` pixels to the right.
export function shiftDiff(a, b, dx, box) {
  const x0 = Math.floor(box[0] * a.w), y0 = Math.floor(box[1] * a.h), x1 = Math.ceil(box[2] * a.w), y1 = Math.ceil(box[3] * a.h);
  let s = 0, n = 0;
  for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) { s += channelSum(px(a, x, y), px(b, x + dx, y)); n += 3; }
  return s / Math.max(n, 1);
}

// [Doruk-Aksoy] Vulkan in both SPIR-V modes; the other APIs run the first side alone.
export const SIDES = [{ name: "vk", cvars: { fua_dg_spirv_optimize: 1 } }, { name: "vk_noopt", cvars: { fua_dg_spirv_optimize: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "viewfog", wad: buildViewFogPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
