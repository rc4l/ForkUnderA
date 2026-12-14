// [Doruk-Aksoy] A_ChangeModel and A_SetModelFlag drawn, UZDoom (its pitch flag from MODELDEF) against ours: exit 0 when each changed prism (swapped, hidden, reskinned, one surface reskinned, another class's MODELDEF, the actor's pitch) and a pistol's swapped HUD model look as UZDoom draws them, and unlike the same prism left alone.
//
// usage:  node scenarios/changemodel.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { prismObj } from "./objmodel.mjs";
import { actorDef } from "../src/decoratechecks.mjs";

const MODEL = 'A_ChangeModel("", 0, "models/", "wide.obj")';
// [Doruk-Aksoy] Each case's actor runs its change once it is spawned; MAP02 stands the unchanged prism in each place.
// [Doruk-Aksoy] The pitched prism turns side-on first, so its tilt leans it across the view, a lean that moves fewer pixels than a swap, hence its lower floor.
// [Doruk-Aksoy] UZDoom's DECORATE cannot call the flag actions (version 4.12, ZScript's), so its pitch prism takes the flag from MODELDEF.
export const CASES = [
  { id: "Swap", action: MODEL },
  { id: "Hide", action: 'A_ChangeModel("", 0, "", "", 0, "", "", CMDL_HIDEMODEL)' },
  { id: "Skin", action: 'A_ChangeModel("", 0, "", "", 0, "models/", "red.png")' },
  { id: "Surface", action: 'A_ChangeModel("", 0, "", "", 0, "models/", "red.png", CMDL_USESURFACESKIN)' },
  { id: "Def", action: 'A_ChangeModel("ZxCmWideDef")' },
  { id: "Pitch", action: "A_SetModelFlag(MDL_USEACTORPITCH)", before: ["A_SetAngle(0)", "A_SetPitch(45)"], floor: 4, uzdoom: { action: "", modeldef: "  UseActorPitch\n" } },
];
const caseClass = (c) => `ZxCm${c.id}`;
const FIRST_NUM = 20300, PLAIN_NUM = 20299;
export const caseSpot = (i) => ({ x: 192 + i * 192, y: 600 });

const PROPS = ["Radius 16", "Height 64", "+NOGRAVITY", "+NOINTERACTION"];
const asSeenBy = (c, uzdoom) => (uzdoom && c.uzdoom ? { ...c, ...c.uzdoom } : c);
const prismStates = (c) => [...[].concat(c.before || []).map((a) => `ELEC A 0 ${a}`), "ELEC A 1", `ELEC A 0 ${c.action}`.trim(), "ELEC A -1", "Stop"];

// [Doruk-Aksoy] Two pistols, one whose Ready state swaps its own HUD model and one left alone.
function pistol(name, change) {
  return `actor ${name} : Pistol\n{\n\tStates\n\t{\n\tReady:\n${change ? `\t\tPISG A 0 ${MODEL}\n` : ""}\tReadyLoop:\n\t\tPISG A 1 A_WeaponReady\n\t\tLoop\n\t}\n}\n`;
}

function decorate(uzdoom) {
  return actorDef("ZxCmPlain", PROPS, ["ELEC A -1", "Stop"], PLAIN_NUM) + actorDef("ZxCmWideDef", PROPS, ["ELEC A -1", "Stop"])
    + CASES.map((c, i) => actorDef(caseClass(c), PROPS, prismStates(asSeenBy(c, uzdoom)), FIRST_NUM + i)).join("")
    + pistol("ZxCmPistol", true) + pistol("ZxCmPlainPistol", false);
}

const frame = (cls, model, frames = "FrameIndex ELEC A 0 0", extra = "") =>
  `Model ${cls}\n{\n  Path "models/"\n  Model 0 "${model}"\n  Scale 1.0 1.0 1.0\n${extra}  ${frames}\n}\n`;
const HUD = ["A", "B", "C", "D", "E"].map((f) => `FrameIndex PISG ${f} 0 0`).join("\n  ");
const HUD_POSE = '  Scale 0.25 0.25 0.25\n  Offset 0 -64 -24\n';

function modeldef(uzdoom) {
  return [frame("ZxCmPlain", "tall.obj"), frame("ZxCmWideDef", "wide.obj"),
    ...CASES.map((c) => frame(caseClass(c), "tall.obj", undefined, asSeenBy(c, uzdoom).modeldef || "")),
    frame("ZxCmPistol", "tall.obj", HUD, HUD_POSE), frame("ZxCmPlainPistol", "tall.obj", HUD, HUD_POSE)].join("\n");
}

function room(changed) {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "BROWN96" } }));
  CASES.forEach((c, i) => m.thing({ ...caseSpot(i), angle: 90, type: changed ? FIRST_NUM + i : PLAIN_NUM }));
  m.thing({ x: 768, y: 150, angle: 90, type: 1 });
  return m;
}

const red = () => { const px = Buffer.alloc(16 * 16 * 3); for (let i = 0; i < 256; i++) px[i * 3] = 220; return encodePNG(16, 16, px); };

export function buildChangeModelPk3({ uzdoom = false } = {}) {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", room(true))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", room(false))) },
    { name: "decorate.txt", data: decorate(uzdoom) },
    { name: "modeldef.txt", data: modeldef(uzdoom) },
    { name: "models/tall.obj", data: prismObj(24, 96, { uzdoomSafe: true }) },
    { name: "models/wide.obj", data: prismObj(48, 24, { uzdoomSafe: true }) },
    { name: "models/red.png", data: red() },
  ]);
}

// [Doruk-Aksoy] Each case 250 units ahead at eye height, as objmodel's prism; and the south wall, with only the weapon to see.
export const VANTAGES = [
  ...CASES.map((c, i) => ({ name: c.id.toLowerCase(), at: { x: caseSpot(i).x, y: 350, z: 0, angle: 90, pitch: 10 } })),
  { name: "hud", at: { x: 768, y: 300, z: 0, angle: 270, pitch: 0 } },
];

// [Doruk-Aksoy] A prism and its neighbours' edges stay out of 0.38-0.62 across; the HUD model sits low in the middle.
const PRISM_BOX = [0.38, 0.15, 0.62, 0.55], HUD_BOX = [0.40, 0.55, 0.60, 0.85];
const checks = (vantage, box, ceiling, floor = 10) => [
  [`${vantage}Uz`, { box, vantage, pair: ["uz", "vk"], ceiling }],
  [`${vantage}Changed`, { box, vantage, pair: ["vk", "vkPlain"], floor }],
];
export const BOXES = { MAP01: Object.fromEntries([...CASES.flatMap((c) => checks(c.id.toLowerCase(), PRISM_BOX, 1, c.floor)), ...checks("hud", HUD_BOX, 3)]) };

const weapon = (cls) => ["r_drawplayersprites 1", `give ${cls}`, `use ${cls}`];
export const SIDES = [
  { name: "uz", uzdoom: true, wad: buildChangeModelPk3({ uzdoom: true }), launchCvars: MUTE, commands: weapon("ZxCmPistol") },
  { name: "vk", launchCvars: MUTE, commands: weapon("ZxCmPistol") },
  { name: "vkPlain", launchCvars: MUTE, commands: ["map MAP02", ...weapon("ZxCmPlainPistol")] },
];

runScenarioIfMain(import.meta.url, () => ({ name: "changemodel", wad: buildChangeModelPk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
