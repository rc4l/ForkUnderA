// [Doruk-Aksoy] Inventory.AltHUDIcon parity with UZDoom: the player starts with an inventory-bar item whose Icon is cyan and AltHUDIcon magenta, and one whose only Icon is blue.
// [Doruk-Aksoy] The alternative HUD must draw magenta and blue and never cyan, in UZDoom's picture and ours.
// usage: node uzdoom/althudiconparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { COLOURS } from "./flipparity.mjs";

const SIDE = 24;
const icon = (rgb) => { const b = Buffer.alloc(SIDE * SIDE * 3); for (let i = 0; i < SIDE * SIDE; i++) b.set(rgb, i * 3); return encodePNG(SIDE, SIDE, b); };

// [Doruk-Aksoy] Each icon: its graphic, its colour, and whether the alternative HUD draws it.
export const ICONS = [
  { name: "ZXALTICN", colour: "M", drawn: true },
  { name: "ZXOWNICN", colour: "C", drawn: false },
  { name: "ZXPLNICN", colour: "B", drawn: true },
];

export const DECORATE = `actor ZxAltIconItem : Inventory
{
	Inventory.Icon "ZXOWNICN"
	Inventory.AltHUDIcon "ZXALTICN"
	Inventory.MaxAmount 1
	+INVENTORY.INVBAR
}
actor ZxPlainIconItem : Inventory
{
	Inventory.Icon "ZXPLNICN"
	Inventory.MaxAmount 1
	+INVENTORY.INVBAR
}
actor ZxIconPlayer : DoomPlayer
{
	Player.StartItem "Pistol"
	Player.StartItem "Fist"
	Player.StartItem "Clip", 50
	Player.StartItem "ZxAltIconItem"
	Player.StartItem "ZxPlainIconItem"
}
`;

export const MAPINFO = 'gameinfo\n{\n\tplayerclasses = "ZxIconPlayer"\n}\n';

// [Doruk-Aksoy] Which icon colour a pixel is by hue, since the HUD draws an unselected item translucent over the room; the grey room and the HUD's fonts are none.
export function hueOf([r, g, b], margin = 60) {
  if (r > g + margin && b > g + margin) return "M";
  if (g > r + margin && b > r + margin) return "C";
  if (b > r + margin && b > g + margin) return "B";
  return null;
}

// [Doruk-Aksoy] How many pixels of the picture are each icon's colour.
export function countColours(img) {
  const counts = Object.fromEntries(ICONS.map((i) => [i.colour, 0]));
  for (let y = 0; y < img.h; y++)
    for (let x = 0; x < img.w; x++) { const hue = hueOf(px(img, x, y)); if (hue) counts[hue]++; }
  return counts;
}

// [Doruk-Aksoy] The icons a picture shows, as their colours in ICONS order, each shown when at least `min` of its pixels are.
export const shown = (counts, min = 64) => ICONS.filter((i) => counts[i.colour] >= min).map((i) => i.colour).join("");
export const EXPECTED = ICONS.filter((i) => i.drawn).map((i) => i.colour).join("");

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 160 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildAltHudIconPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: MAPINFO },
    ...ICONS.map((i) => ({ name: `graphics/${i.name}.png`, data: icon(COLOURS[i.colour]) })),
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The alternative HUD over the view, in place of the framing's empty screen.
export const HUD_CVARS = { screenblocks: 11, hud_althud: 1 };

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "althudiconparity-"));
  const file = path.join(out, "althudiconparity.pk3");
  fs.writeFileSync(file, buildAltHudIconPk3());
  let failed = 0;
  const uzCounts = countColours(decodePNG(uzdoomShot(file, "MAP01", out, parityUzdoomBackend(args), HUD_CVARS)));
  const uz = shown(uzCounts);
  const uzOk = uz === EXPECTED;
  console.log(`MAP01 the alternative HUD draws an item's AltHUDIcon over its Icon (want ${EXPECTED})\n  ${"UZDoom".padEnd(8)} ${uz} ${JSON.stringify(uzCounts)}${uzOk ? "" : "  UNEXPECTED"}`);
  failed += uzOk ? 0 : 1;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "althudicon", api, cvars: HUD_CVARS });
    const counts = countColours(decodePNG(shot));
    const ours = shown(counts);
    const ok = ours === uz;
    console.log(`  ${api.padEnd(8)} ${ours} ${JSON.stringify(counts)}  ${ok ? "ok" : `MISMATCH (${shot})`}`);
    failed += ok ? 0 : 1;
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} mismatch(es); shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
