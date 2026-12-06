// [MGOOOOOO] StickHostAlpha (features/sticky): a bright drill stuck in front of the player's own eyes fades when its StickHostAlpha drops to 0.25, and one stuck to something else does not, Vulkan captured before and after: exit 0 when only the first changes.
//
// usage:  node scenarios/stickyalpha.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { handleOf } from "../src/countedactors.mjs";

const ONE = 65536;
const STICK = 24100;
const APROP_STICKHOSTALPHA = 61;
// [MGOOOOOO] fua_Stick's flags: at the given offset, as forward, right and up, turning with the host.
const AHEAD = 1 | 2 | 4;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  return m;
}

export const DECORATE = `
Actor ZXAlphaDrill
{
  Radius 4
  Height 8
  Scale 3.0
  RenderStyle Translucent
  Alpha 1.0
  +NOGRAVITY
  +BRIGHT
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}

Actor ZXAlphaStand
{
  Radius 4
  Height 8
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}
`;

const spawn = (cls, x, y, z, tid) => [...callFunc(ACSF.SpawnForced, [cls, x * ONE, y * ONE, z * ONE, tid, 0]), PCD.DROP];
const setAlpha = (tid, value) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_STICKHOSTALPHA, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];

// [MGOOOOOO] Script 1, puked by the player: drill 100 stuck 64 ahead of the player's body, 28 up; drill 102 stuck to stand 101, 128 ahead and 64 to the left. Script 2 sets both to 0.25.
export function behavior() {
  const one = [
    ...spawn(0, 200, 256, 28, 100), ...callFunc(STICK, [handleOf(100), handleOf(0), AHEAD, 64 * ONE, 0, 28 * ONE]), PCD.DROP,
    ...spawn(1, 192, 320, 0, 101), ...spawn(0, 192, 320, 28, 102), ...callFunc(STICK, [handleOf(102), handleOf(101)]), PCD.DROP,
    PCD.TERMINATE,
  ];
  const two = [...setAlpha(100, ONE / 4), ...setAlpha(102, ONE / 4), PCD.TERMINATE];
  return acsScripts([{ code: one, open: false, number: 1 }, { code: two, open: false, number: 2 }], ["ZXAlphaDrill", "ZXAlphaStand"]);
}

export function buildStickyAlphaPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

export const VANTAGES = [{ name: "ahead", at: { x: 64, y: 256, z: 0, angle: 0, pitch: 0 } }];

export const STEPS = [
  { name: "opaque", commands: ["r_drawplayersprites 0", "crosshair 0", "puke 1", 800] },
  { name: "faded", commands: ["puke 2", 800] },
];

// [MGOOOOOO] Where each drill is drawn: the one on the player's body ahead and a little low, the other left of it and further off.
export const AHEAD_BOX = [0.42, 0.46, 0.58, 0.72];
export const LEFT_BOX = [0.25, 0.4, 0.35, 0.62];
export const BOXES = { MAP01: {
  faded: { box: AHEAD_BOX, pair: ["opaque", "faded"], floor: 4 },
  kept: { box: LEFT_BOX, pair: ["opaque", "faded"], ceiling: 0.5 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "stickyalpha", wad: buildStickyAlphaPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES }), compareSequence);
