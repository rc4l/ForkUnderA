// [MGOOOOOO] The hitbox view's attack box over a reversed player's body (features/reverse-gravity, features/hitboxviz): two bodies whose hit height is less than half their own, one standing and one reversed on the ceiling, seen from half way up the room: exit 0 when the reversed one's attack box hangs from its feet, the standing one's box turned over about the picture's middle.
//
// usage:  node scenarios/reversegravityhitbox.mjs [port]   (fuactl scenarios reversegravityhitbox --d3d11 --d3d12 for the other APIs)
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, grab, MUTE } from "../src/template.mjs";
import { resolveEngine, slashed } from "../src/launch.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { isMagenta } from "./hitboxonetic.mjs";
import * as cap from "../src/capture.mjs";

const CEILING = 256;
const BODY = { height: 96, hitHeight: 40 };
const EDNUM = 20310;
// [MGOOOOOO] The player looks north from an eye half way up, the standing body to its left and the reversed one to its right.
const EYE = { x: 512, y: 128, z: 0, angle: 90, pitch: 0 };

export function buildHitboxPk3() {
  const decorate = `${[["ZxHbStands", ""], ["ZxHbHangs", "+REVERSEGRAVITY"]].map(([name, flag], i) => `actor ${name} : PlayerPawn ${EDNUM + i}
{
  Radius 16
  Height ${BODY.height}
  HitHeight ${BODY.hitHeight}
  ${flag}
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}
`).join("")}actor ZxHbEye : DoomPlayer
{
  Height 140
  Player.ViewHeight ${CEILING / 2}
}
`;
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 432, y: 448, angle: 90, type: EDNUM });
  m.thing({ x: 592, y: 448, angle: 90, type: EDNUM + 1 });
  m.thing({ x: EYE.x, y: EYE.y, angle: EYE.angle, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: decorate },
    { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "ZxHbEye"\n}\nmap MAP01 "Hung hitboxes"\n{\n}\n` }]);
}

// [MGOOOOOO] The attack boxes alone in magenta, the bodies' own boxes black.
export const OVERLAY = ["cl_fua_hitbox 1", "cl_fua_hitbox_self 0", 'cl_fua_hitbox_color "00 00 00"', 'cl_fua_hitbox_attackcolor "ff 00 ff"', "cl_fua_hitbox_linewidth 3", "r_drawplayersprites 0"];

// [MGOOOOOO] The first and last rows with magenta in a half of the picture, null with none.
export function magentaRows(img, [x0, x1]) {
  let top = null, bottom = null;
  for (let y = 0; y < img.h; y++) for (let x = x0; x < x1; x++) if (isMagenta(img, x, y)) { top ??= y; bottom = y; break; }
  return top === null ? null : { top, bottom };
}

// [MGOOOOOO] A line's width, and the row the picture's middle falls between.
const CLOSE = 4;

// [MGOOOOOO] What is wrong with a picture: the standing box over the floor's half alone, and the hung one its rows turned over about the middle.
export function judgeHitboxes(img) {
  const mid = img.w >> 1;
  const stands = magentaRows(img, [0, mid]), hangs = magentaRows(img, [mid, img.w]);
  if (!stands || !hangs) return [`no attack box over the ${stands ? "reversed" : "standing"} body`];
  const turned = { top: img.h - 1 - stands.bottom, bottom: img.h - 1 - stands.top };
  const faults = stands.top > img.h / 2 ? [] : [`the standing body's box takes rows ${stands.top}-${stands.bottom}, past the picture's middle`];
  if (Math.abs(hangs.top - turned.top) > CLOSE || Math.abs(hangs.bottom - turned.bottom) > CLOSE) faults.push(`the reversed body's box takes rows ${hangs.top}-${hangs.bottom}, not ${turned.top}-${turned.bottom}, the standing one's turned over`);
  return faults;
}

// [MGOOOOOO] Pictured once the reversed body has risen to its ceiling.
export async function judgeLaunch(c, inst, label, { side } = {}) {
  await c.rpc("sim.resume", {}).catch(() => {});
  for (const line of OVERLAY) await cap.exec(c, line);
  await cap.waitTics(c, 60);
  const shot = await grab(c, slashed(resolveEngine()), `reversegravityhitbox_${label.replace(/\W+/g, "_")}`, EYE, side);
  if (!shot) return { line: `FAIL ${label}: no picture`, failed: 1 };
  const faults = judgeHitboxes(decodePNG(shot));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${shot})`, failed: 1 } : { line: `PASS ${label}: the reversed body's attack box hangs from its feet`, failed: 0 };
}

export const SIDES = [{ name: "rghitbox", launchCvars: { ...MUTE, crosshair: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravityhitbox", wad: buildHitboxPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
