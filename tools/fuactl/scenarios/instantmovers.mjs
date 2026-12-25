// [Doruk-Aksoy] A ceiling and a floor that jump their whole way in one tic, over and over: exit 0 when no frame draws either anywhere between its two ends, as NT2F MAP34's fan, whose blades are ceilings that jump, was drawn falling through its room.
//
// usage:  node scenarios/instantmovers.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD, AcsScript } from "../src/acs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, px } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 };
export const CEILING_TAG = 5, FLOOR_TAG = 6, JUMP = 192, START_SCRIPT = 2;
// [Doruk-Aksoy] Tics from one jump to the next, so one frame in this many falls in a jump's tic.
export const EVERY = 3;
export const FRAMES = 40;
export const VANTAGE = { x: 64, y: 256, z: 64, angle: 0, pitch: 0 };
// [Doruk-Aksoy] Each block's picture: the columns inside it, and the rows its face covers when it is out, as shares of the frame.
export const BLOCKS = [
  { name: "ceiling", box: [0.33, 0.05, 0.45, 0.8] },
  { name: "floor", box: [0.56, 0.05, 0.67, 0.8] },
];
// [Doruk-Aksoy] A face's height as a share of its tallest, below and above which it stands at one of its ends.
export const AT_END = [0.05, 0.95];

// [Doruk-Aksoy] Eighths of a unit a tic, twice the jump's way.
const SPEED = 8 * JUMP * 2;
export const JUMPER = 12001;
// [Doruk-Aksoy] MAP02's jumps, by an actor, whose movers first run the tic after they are made, where a script's (MAP01) jump and end in the tic that made them.
const DECORATE = `actor FuaJumper ${JUMPER} { +NOBLOCKMAP +NOGRAVITY States { Spawn: TNT1 A 70
  Jump: TNT1 A 0 Ceiling_LowerByValue(${CEILING_TAG}, ${SPEED}, ${JUMP}) TNT1 A ${EVERY} Floor_RaiseByValue(${FLOOR_TAG}, ${SPEED}, ${JUMP})
  TNT1 A 0 Ceiling_RaiseByValue(${CEILING_TAG}, ${SPEED}, ${JUMP}) TNT1 A ${EVERY} Floor_LowerByValue(${FLOOR_TAG}, ${SPEED}, ${JUMP}) goto Jump } }`;

// [Doruk-Aksoy] A room with a block of ceiling and a block of floor that jump JUMP units out and back every EVERY tics, their faces red, set jumping by script START_SCRIPT on MAP01 and by an actor on MAP02; addStarts adds a netgame's starts.
export function buildInstantMoversWad(addStarts = () => {}) {
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE) }, ...jumpMap("MAP01", addStarts), ...jumpMap("MAP02", addStarts)]);
}

function jumpMap(name, addStarts) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 640, 512, ROOM, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  m.block(384, 288, 512, 416, { ...ROOM, id: CEILING_TAG }, room, () => ({ texturetop: "REDWALL" }));
  m.block(384, 96, 512, 224, { ...ROOM, id: FLOOR_TAG }, room, () => ({ texturebottom: "REDWALL" }));
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  addStarts(m);
  if (name === "MAP02") {
    m.thing({ x: 600, y: 32, angle: 0, type: JUMPER });
    return mapLumps(name, m);
  }
  const both = (ceiling, floor) => [...callSpecial(ceiling, [CEILING_TAG, SPEED, JUMP]), ...callSpecial(floor, [FLOOR_TAG, SPEED, JUMP]), PCD.DELAYDIRECT, EVERY];
  const script = new AcsScript().label("jump").emit(...both(SPECIAL.Ceiling_LowerByValue, SPECIAL.Floor_RaiseByValue))
    .emit(...both(SPECIAL.Ceiling_RaiseByValue, SPECIAL.Floor_LowerByValue)).jump(PCD.GOTO, "jump");
  return mapLumps(name, m, { behavior: acs0(script.words(), [], { open: false, number: START_SCRIPT }) });
}

// [Doruk-Aksoy] The share of box's rows that are mostly red.
export function redRows(img, [x0, y0, x1, y1]) {
  const [l, r, t, b] = [Math.round(x0 * img.w), Math.round(x1 * img.w), Math.round(y0 * img.h), Math.round(y1 * img.h)];
  let rows = 0;
  for (let y = t; y < b; y++) {
    let red = 0;
    for (let x = l; x < r; x += 4) { const [cr, cg, cb] = px(img, x, y); if (cr > 2 * cg && cr > 2 * cb) red++; }
    if (red * 4 > (r - l) / 2) rows++;
  }
  return rows / (b - t);
}

// [Doruk-Aksoy] The verdict over each block's red shares, one a frame: each seen at both its ends and never between them.
export function judgeJumps(label, shares) {
  const faults = [], said = [];
  for (const { name } of BLOCKS) {
    const got = shares[name], tallest = Math.max(...got, 0);
    const of = got.map((s) => (tallest > 0 ? s / tallest : 0));
    const home = of.filter((s) => s <= AT_END[0]).length, out = of.filter((s) => s >= AT_END[1]).length, between = of.filter((s) => s > AT_END[0] && s < AT_END[1]);
    if (home < 3 || out < 3) faults.push(`the ${name} was seen home in ${home} and out in ${out} of ${got.length} frames`);
    if (between.length) faults.push(`${between.length} of ${got.length} frames draw the ${name} between its ends (${between.slice(0, 4).map((s) => s.toFixed(2)).join(", ")} of the way)`);
    said.push(`the ${name} home in ${home} and out in ${out}`);
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${said.join(", ")} of ${FRAMES} frames, never between`, failed: 0 };
}

// [Doruk-Aksoy] FRAMES pictures of the jumping blocks from c, which stands at VANTAGE.
export async function watchJumps(c, label, prefix) {
  // [Doruk-Aksoy] No console lines over the faces.
  await cap.exec(c, "con_notifytime 0");
  await cap.sleep(300);
  const dir = tempDir(prefix), shares = Object.fromEntries(BLOCKS.map((b) => [b.name, []]));
  for (let i = 0; i < FRAMES; i++) {
    // [Doruk-Aksoy] Uneven waits, so the shots never fall in step with the jumps.
    await cap.sleep((i * 37) % 100);
    const file = await captureVulkan(c, path.join(dir, `${i}.png`));
    if (!file) return { line: `FAIL ${label}: no capture of frame ${i}`, failed: 1 };
    const img = decodePNG(file);
    for (const b of BLOCKS) shares[b.name].push(redRows(img, b.box));
  }
  return judgeJumps(label, shares);
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("player.setpos", VANTAGE);
  await cap.exec(c, `puke ${START_SCRIPT}`);
  await cap.waitTics(c, 70);
  return watchJumps(c, label, "instantmovers-");
}

runScenarioIfMain(import.meta.url, () => ({ name: "instantmovers", wad: buildInstantMoversWad(), maps: ["MAP01", "MAP02"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
