// [Doruk-Aksoy] SpriteAngle and SpriteRotation parity with UZDoom (uzdoom@dfed6ac1fb): eight-rotation actors plain, under +SPRITEANGLE by the property and by A_SetSpriteAngle,
// [Doruk-Aksoy] turned by SpriteRotation and A_SetSpriteRotation, and locked with a rotation the lock overrides; each read by its quarters' colours, which must be UZDoom's.
// usage: node uzdoom/spriteangleparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { ROTATION_COLOURS, rotationPicture, spriteSpans, quarters } from "./flipparity.mjs";

// [Doruk-Aksoy] Each actor's flags, properties and the action its second state runs (a first state's action never does).
export const ACTORS = [
  { cls: "ZxSaPlain", lines: [] },
  { cls: "ZxSaLocked", lines: ["+SPRITEANGLE", "SpriteAngle 90"] },
  { cls: "ZxSaTurned", lines: ["SpriteRotation 135"] },
  { cls: "ZxSaLockAction", lines: ["+SPRITEANGLE"], action: "A_SetSpriteAngle(225)" },
  { cls: "ZxSaTurnAction", lines: [], action: "A_SetSpriteRotation(270)" },
  { cls: "ZxSaLockOverTurn", lines: ["+SPRITEANGLE", "SpriteAngle 45", "SpriteRotation 180"] },
];
const PLAYER_X = 576, PLAYER_Y = 64, ROW_Y = 700;
const XS = [304, 416, 528, 640, 752, 848];
// [Doruk-Aksoy] Each faces 90 degrees off the line the player sees it along, so its plain rotation sits mid-sector and a turn lands mid-sector too.
const facing = (x) => Math.round((Math.atan2(ROW_Y - PLAYER_Y, x - PLAYER_X) * 180) / Math.PI) - 90;

export function buildSpriteAnglePk3() {
  const decorate = ACTORS.map((a, i) => [`actor ${a.cls} ${20270 + i}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION",
    ...a.lines.map((l) => `\t${l}`), "\tStates", "\t{", "\tSpawn:", "\t\tZXRT A 1", ...(a.action ? [`\t\tZXRT A 0 ${a.action}`] : []), "\t\tZXRT A -1", "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: XS[i], y: ROW_Y, angle: facing(XS[i]), type: 20270 + i }));
  m.thing({ x: PLAYER_X, y: PLAYER_Y, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    ...ROTATION_COLOURS.map((_, i) => ({ name: `sprites/ZXRTA${i + 1}.png`, data: rotationPicture(i) })),
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Every actor's quarters in a picture, or why it cannot be read.
export function readActors(img) {
  const spans = spriteSpans(img);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  return { quarters: spans.map((s) => quarters(img, s)) };
}

// [Doruk-Aksoy] Each actor whose quarters differ from UZDoom's.
export const judgeAngles = (uz, ours) => ACTORS.flatMap((a, i) => (uz[i] === ours[i] ? [] : [`${a.cls} reads ${ours[i]}, UZDoom ${uz[i]}`]));

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "spriteangleparity-"));
  const file = path.join(out, "spriteangleparity.pk3");
  fs.writeFileSync(file, buildSpriteAnglePk3());
  // [Doruk-Aksoy] UZDoom's OpenGL now and then shows the room without its sprites, so a picture it cannot read is taken again (flipparity's).
  let uz = null, uzShot = null;
  for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
    uzShot = uzdoomShot(file, "MAP01", path.join(out, `try${i}`), parityUzdoomBackend(args));
    uz = readActors(decodePNG(uzShot));
  }
  if (uz.fault) { console.log(`UZDoom: ${uz.fault} (${uzShot})`); return 2; }
  console.log(`${"UZDoom".padEnd(8)} ${uz.quarters.join(" ")}`);
  // [Doruk-Aksoy] The plain one and the locked or turned ones must not all read alike, or the picture tests nothing.
  if (new Set(uz.quarters).size < 4) { console.log("UZDoom's actors read too alike to tell the angles apart"); return 2; }
  let failed = 0;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "spriteangleparity", api });
    const ours = readActors(decodePNG(shot));
    const faults = ours.fault ? [ours.fault] : judgeAngles(uz.quarters, ours.quarters);
    if (!ours.fault) console.log(`${api.padEnd(8)} ${ours.quarters.join(" ")}`);
    console.log(faults.length ? `FAIL ${api}: ${faults.join("; ")} (${shot})` : `PASS ${api}: ${ACTORS.length} sprites read as UZDoom's`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
