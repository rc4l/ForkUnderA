// [Doruk-Aksoy] Shared by the "which blocks draw" parity scripts: solid-coloured actors standing north of the player in a lit grey room, each judged by whether
// [Doruk-Aksoy] its colour shows in UZDoom's picture and ours. A block is { cls, num, colour, ahead, x, drawn, props: [DECORATE lines], parent, states, defs }.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { COLOURS } from "./flipparity.mjs";
import { hueOf } from "./althudiconparity.mjs";

const W = 32, H = 64;
export const solidBlock = (rgb) => { const b = Buffer.alloc(W * H * 3); for (let i = 0; i < W * H; i++) b.set(rgb, i * 3); return encodePNG(W, H, b, { grab: [W / 2, H] }); };

export const PLAYER = { x: 512, y: 128 };
// [Doruk-Aksoy] A block's sprite, named by its colour so blocks of one colour share it.
export const blockSprite = (b) => `ZXB${b.colour}`;

// [Doruk-Aksoy] A block's actor: its own lines, or only what it adds to its parent's; its Spawn states are b.states when given, else its sprite held.
export function blockDecorate(b) {
  const own = b.parent ? [] : ["Radius 16", "Height 64", "+NOGRAVITY", "+NOINTERACTION"];
  const states = b.states || [`${blockSprite(b)} A -1`, "Stop"];
  return [`actor ${b.cls}${b.parent ? ` : ${b.parent}` : ""} ${b.num}`, "{", ...[...own, ...(b.props || [])].map((p) => `\t${p}`),
    "\tStates", "\t{", "\tSpawn:", ...states.map((st) => `\t\t${st}`), "\t}", "}"].join("\n");
}

export function buildBlocksMap(blocks) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  for (const b of blocks) m.thing({ x: b.x, y: PLAYER.y + b.ahead, angle: 270, type: b.num });
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 90, type: 1 });
  return m;
}

export function buildBlocksPk3(blocks, extra = []) {
  const colours = [...new Set(blocks.map((b) => b.colour))];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildBlocksMap(blocks))) },
    { name: "decorate.txt", data: blocks.map((b) => (b.defs || "") + blockDecorate(b)).join("\n") + "\n" },
    ...colours.map((c) => ({ name: `sprites/ZXB${c}A0.png`, data: solidBlock(COLOURS[c]) })),
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
    ...extra,
  ]);
}

// [Doruk-Aksoy] The block colours a picture shows, each once in the blocks' order, when at least `min` of its pixels are.
export function shownBlocks(img, blocks, min = 64) {
  const counts = Object.fromEntries(blocks.map((b) => [b.colour, 0]));
  for (let y = 0; y < img.h; y++)
    for (let x = 0; x < img.w; x++) { const hue = hueOf(px(img, x, y)); if (hue in counts) counts[hue]++; }
  return [...new Set(blocks.map((b) => b.colour))].filter((c) => counts[c] >= min).join("");
}

// [Doruk-Aksoy] The colours that must show: those of drawn blocks, none of which may share a colour with a hidden one.
export function expectedBlocks(blocks) {
  const drawn = new Set(blocks.filter((b) => b.drawn).map((b) => b.colour));
  if (blocks.some((b) => !b.drawn && drawn.has(b.colour))) throw new Error("a hidden block shares its colour with a drawn one");
  return [...new Set(blocks.map((b) => b.colour))].filter((c) => drawn.has(c)).join("");
}

// [Doruk-Aksoy] Shoots the blocks' map in UZDoom and ours on each API; UZDoom must show what is expected and ours what UZDoom shows. The exit code.
export async function runBlockParity({ name, what, blocks, extra = [], args }) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (f) => (args.includes(f) ? args[args.indexOf(f) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), `${name}-`));
  const file = path.join(out, `${name}.pk3`);
  fs.writeFileSync(file, buildBlocksPk3(blocks, extra));
  const want = expectedBlocks(blocks);
  let failed = 0;
  const uz = shownBlocks(decodePNG(uzdoomShot(file, "MAP01", out, parityUzdoomBackend(args))), blocks);
  console.log(`MAP01 ${what} (want ${want})\n  ${"UZDoom".padEnd(8)} ${uz}${uz === want ? "" : "  UNEXPECTED"}`);
  failed += uz === want ? 0 : 1;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: name, api });
    const ours = shownBlocks(decodePNG(shot), blocks);
    console.log(`  ${api.padEnd(8)} ${ours}  ${ours === uz ? "ok" : `MISMATCH (${shot})`}`);
    failed += ours === uz ? 0 : 1;
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} mismatch(es); shots in ${out}`);
  return failed ? 1 : 0;
}
