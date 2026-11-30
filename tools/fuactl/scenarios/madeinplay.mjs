// [rc4l] What a player first does in a level: floor and wall marks, the automap, the menu, a horizon and a reflective floor coming into view, the status bar filling: exit 0 when none of it makes a shader or pipeline, each a compile the frame waits on.
// [Doruk-Aksoy] And a post-process shader of each stage turned on, whose programs are made at launch.
// [Doruk-Aksoy] And GLDEFS-shaded sprites, models and a weapon first seen in play, each judged by its shader's green on screen too.
//
// usage:  node scenarios/madeinplay.mjs [port]
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, hudMessage, HUDMSG_ADDBLEND, PCD } from "../src/acs.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { statOf } from "./ticoverload.mjs";
import { prismObj } from "./objmodel.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG } from "../src/pngcore.mjs";

const FLOOR_TAG = 7;

// [Doruk-Aksoy] A post-process shader for each stage, off until a step turns them on; a wad finds its lumps by their short names.
const POST_STAGES = ["beforebloom", "scene", "screen"];
const POST_LUMPS = [
  { name: "GLDEFS", data: POST_STAGES.map((s) => `HardwareShader PostProcess ${s}\n{\n\tName "mip_${s}"\n\tShader "PPINVERT" 330\n}\n`).join("") },
  { name: "PPINVERT", data: "void main()\n{\n\tFragColor = vec4(1.0 - texture(InputTexture, TexCoord).rgb, 1.0);\n}\n" },
];
// [Doruk-Aksoy] One shader painting every texel green, on a sprite, a model's skin and a weapon, none of which the level draws.
const GREEN_FP = "vec4 ProcessTexel()\n{\n\treturn vec4(0.0, 1.0, 0.0, getTexel(vTexCoord.st).a);\n}\n";
const SHADED_LUMPS = [
  // [Doruk-Aksoy] A white HUD graphic a closed script shows, through a copy of the shader of its own, since the fullscreen HUD draws MEDIA0 through zxgreen's 2D pipeline from the first frame.
  { name: "graphics/ZXHUDG.png", data: encodePNG(128, 128, Buffer.alloc(128 * 128 * 3, 255)) },
  { name: "gldefs.txt", data: [["Sprite \"MEDIA0\"", "zxgreen"], ["Texture \"BROWN1\"", "zxgreen"], ["Sprite \"SHTGA0\"", "zxgreen"], ["ZXHUDG", "zxhud"]]
    .map(([t, s]) => `HardwareShader ${t}\n{\n\tShader "shaders/${s}.fp"\n}\n`).join("") },
  { name: "shaders/zxgreen.fp", data: GREEN_FP },
  { name: "shaders/zxhud.fp", data: GREEN_FP },
  { name: "models/zxgreen.obj", data: prismObj(8, 24).replaceAll("usemtl STARTAN2", "usemtl BROWN1") },
  { name: "decorate.txt", data: [["ZXShadedSprite", "MEDI", "Normal"], ["ZXShadedSpriteAdd", "MEDI", "Add"], ["ZXShadedModel", "ELEC", "Normal"], ["ZXShadedModelAdd", "ELEC", "Add"]]
    .map(([name, sprite, style]) => `Actor ${name}\n{\n  Radius 16\n  Height 64\n  RenderStyle ${style}\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ${sprite} A -1\n    Stop\n  }\n}\n`).join("") },
  { name: "modeldef.txt", data: ["ZXShadedModel", "ZXShadedModelAdd"].map((n) => `Model ${n}\n{\n  Path "models/"\n  Model 0 "zxgreen.obj"\n  FrameIndex ELEC A 0 0\n}\n`).join("") },
];

// [Doruk-Aksoy] The share of the frame a shaded step reads its green from, above the status bar, and how many green pixels show it drew shaded.
export const SHADED_BOX = [0.1, 0.05, 0.9, 0.83];
export const SHADED_PIXELS = 200;

// [Doruk-Aksoy] How many pixels of `box` in decoded frame `p` are the shader's green.
export function greenPixels(p, box = SHADED_BOX) {
  let green = 0;
  for (let y = Math.floor(p.h * box[1]); y < Math.ceil(p.h * box[3]); y++)
    for (let x = Math.floor(p.w * box[0]); x < Math.ceil(p.w * box[2]); x++) {
      const i = (y * p.w + x) * p.channels;
      if (p.data[i + 1] > p.data[i] + 60 && p.data[i + 1] > p.data[i + 2] + 60) green++;
    }
  return green;
}

const postSteps = (v) => POST_STAGES.flatMap((s) => [`shaderenable mip_${s} ${v}`, "wait:300"]);

// [Doruk-Aksoy] The closed script that shows the shaded HUD graphic for a second, once as it is and once added to the screen (HUDMSG_ADDBLEND), the two blends a HudMessage draws with.
export const HUD_SCRIPT = 2;

// [rc4l] A long room whose north end, behind the player at the start, holds a reflective floor and a horizon line.
// [Doruk-Aksoy] A pk3, since GL finds a shader by its full path and a wad's lumps have none.
export function buildMadeInPlayPk3() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    (edge) => (edge === "north" ? { side: { texturemiddle: "STARTAN2" }, line: { special: SPECIAL.Line_Horizon } } : { side: { texturemiddle: "STARTAN2" } }));
  m.block(128, 1200, 896, 1900, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT1", textureceiling: "CEIL3_5", lightlevel: 192, id: FLOOR_TAG }, room);
  m.thing({ x: 512, y: 200, angle: 270, type: 1 });
  const script = acsScripts([
    { code: [...callSpecial(SPECIAL.Sector_SetPlaneReflection, [FLOOR_TAG, 160, 0]), PCD.TERMINATE], open: true, number: 1 },
    { code: [PCD.PUSHNUMBER, 0, PCD.SETFONT, ...hudMessage(1, { id: 1, hold: 1 }), ...hudMessage(1, { id: 2, hold: 1, y: 0.3, type: HUDMSG_ADDBLEND }), PCD.TERMINATE],
      open: false, number: HUD_SCRIPT },
  ], ["ZXHUDG", "A"]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: script })) }, ...POST_LUMPS, ...SHADED_LUMPS]);
}

// [rc4l] Each step: what it does, then the console steps and the view it is done from.
export const STEPS = [
  { action: "floor marks", at: { x: 512, y: 200, z: 0, yaw: 270, pitch: 60 }, commands: ["+attack", "wait:500", "-attack"] },
  { action: "wall marks", at: { x: 512, y: 200, z: 0, yaw: 270, pitch: 0 }, commands: ["+attack", "wait:500", "-attack"] },
  { action: "automap", commands: ["togglemap", "wait:500", "togglemap"] },
  { action: "menu", commands: ["menu_main", "wait:500", "closemenu"] },
  { action: "horizon and reflective floor", at: { x: 512, y: 600, z: 0, yaw: 90, pitch: 10 }, commands: ["wait:500"] },
  // [Doruk-Aksoy] The weapon drawn again, which the template hides; each spawn faces a wall of its own, so a step's green is its own.
  { action: "shaded weapon raised", at: { x: 512, y: 200, z: 0, yaw: 270, pitch: 0 }, commands: ["r_drawplayersprites 1", "give Shotgun", "use Shotgun", "wait:1000"], shaded: true },
  { action: "shaded sprite and model", at: { x: 512, y: 200, z: 0, yaw: 0, pitch: 0 }, commands: ["r_drawplayersprites 0", "summon ZXShadedSprite", "summon ZXShadedModel", "wait:500"], shaded: true },
  { action: "additive shaded sprite and model", at: { x: 512, y: 200, z: 0, yaw: 180, pitch: 0 }, commands: ["summon ZXShadedSpriteAdd", "summon ZXShadedModelAdd", "wait:500"], shaded: true },
  // [Doruk-Aksoy] Facing the bare south wall, so its green is the HUD graphic's alone.
  { action: "shaded HUD graphic", at: { x: 512, y: 200, z: 0, yaw: 270, pitch: 0 }, commands: ["r_drawplayersprites 0", `puke ${HUD_SCRIPT}`, "wait:300"], shaded: true },
  { action: "status bar", commands: ["give all", "wait:500"] },
  // [Doruk-Aksoy] `ran` names the counter that must show the step drew at all, so a shader left out cannot pass it.
  { action: "post-process shaders on and off", commands: [...postSteps(1), ...postSteps(0)], ran: "gpu/post/passes" },
];

// [rc4l] The verdict: every step made no shader and no pipeline.
export function judgeMadeInPlay(label, steps) {
  if (!steps.length || steps.some((s) => !Number.isFinite(s.shaders) || !Number.isFinite(s.pipelines)))
    return { line: `FAIL ${label}: no gpu/made/shaders or gpu/made/pipelines to read`, failed: 1 };
  const idle = steps.filter((s) => s.ran !== undefined && !(s.ran > 0));
  if (idle.length) return { line: `FAIL ${label}: ${idle.map((s) => s.action).join(", ")} never drew`, failed: 1 };
  const made = steps.filter((s) => s.shaders > 0 || s.pipelines > 0);
  if (made.length) return { line: `FAIL ${label}: made in play by ${made.map((s) => `${s.action} (${s.shaders} shaders, ${s.pipelines} pipelines)`).join(", ")}`, failed: 1 };
  return { line: `PASS ${label}: ${steps.length} steps made no shader or pipeline`, failed: 0 };
}

// [rc4l] The shaders and pipelines made so far, after a wait past their gauges' half-second interval.
async function madeSoFar(c) {
  await cap.sleep(700);
  const rows = parseConsoleJson(await cap.exec(c, "fua_stats json gpu/made/"));
  return { shaders: statOf(rows, "gpu/made/shaders", "last"), pipelines: statOf(rows, "gpu/made/pipelines", "last") };
}

// [Doruk-Aksoy] The shader's green pixels on screen now, or 0 when there are too few to show a shaded draw.
async function shadedSoFar(c, action) {
  const shot = await captureVulkan(c, path.join(os.tmpdir(), `fua-madeinplay-${action.replaceAll(" ", "-")}.png`));
  const green = shot ? greenPixels(decodePNG(shot)) : 0;
  return green >= SHADED_PIXELS ? green : 0;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 35);
  let before = await madeSoFar(c);
  const steps = [];
  for (const step of STEPS) {
    if (step.at) await c.rpc("player.setpos", { x: step.at.x, y: step.at.y, z: step.at.z, angle: step.at.yaw, pitch: step.at.pitch });
    for (const command of step.commands) {
      if (command.startsWith("wait:")) await cap.sleep(Number(command.slice(5)));
      else await cap.exec(c, command, { quietMs: 60 });
    }
    const ran = step.ran ? statOf(parseConsoleJson(await cap.exec(c, `fua_stats json ${step.ran}`)), step.ran, "max")
      : step.shaded ? await shadedSoFar(c, step.action) : undefined;
    const after = await madeSoFar(c);
    steps.push({ action: step.action, shaders: after.shaders - before.shaders, pipelines: after.pipelines - before.pipelines, ran });
    before = after;
  }
  return judgeMadeInPlay(label, steps);
}

runScenarioIfMain(import.meta.url, () => ({ name: "madeinplay", wad: buildMadeInPlayPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
