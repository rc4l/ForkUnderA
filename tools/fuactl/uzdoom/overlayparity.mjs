// [Doruk-Aksoy] Weapon layer transform parity with UZDoom: A_OverlayRotate, A_OverlayPivot, A_OverlayPivotAlign, A_OverlayScale about the pivot, A_OverlayVertexOffset,
// [Doruk-Aksoy] PSPF_FLIP turning them round, an A_Overlay layer of its own and A_OverlayTranslation; each case's magenta, green and red pixels, read by count and centre, must be UZDoom's.
// usage: node uzdoom/overlayparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--only a,b]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { COLOURS, colourOf } from "./flipparity.mjs";
import { WEAPON_CVARS } from "./weaponscaleparity.mjs";

const W = 64, H = 32;
// [Doruk-Aksoy] The frame: magenta left, green right, so a turn or flip shows in where each half lands; offset to sit about the screen's middle.
const frame = () => {
  const b = Buffer.alloc(W * H * 3);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) b.set(COLOURS[x < W / 2 ? "M" : "G"], (y * W + x) * 3);
  return encodePNG(W, H, b, { grab: [-128, -110] });
};

// [Doruk-Aksoy] Each case's weapon Ready actions (on its own layer, 0) and, when it has one, its overlay's on layer 2, whose weapon layer then shows nothing.
export const CASES = {
  plain: { ready: [] },
  rotate: { ready: ["A_OverlayPivot(0, 0.5, 0.5)", "A_OverlayRotate(0, 45)"] },
  scale: { ready: ["A_OverlayScale(0, 1.5, 0)"] },
  scalezeroy: { ready: ["A_OverlayScale(0, 1.5, 0, WOF_ZEROY)", "A_OverlayScale(0, 0, 2, WOF_KEEPX|WOF_ADD)"] },
  align: { ready: ["A_OverlayPivotAlign(0, PSPA_RIGHT, PSPA_BOTTOM)", "A_OverlayScale(0, 0.5)"] },
  pixelpivot: { ready: ["A_OverlayFlags(0, PSPF_PIVOTPERCENT, false)", "A_OverlayPivot(0, 16, 8)", "A_OverlayRotate(0, -30)"] },
  vertex: { ready: ["A_OverlayVertexOffset(0, 3, 30, 20)", "A_OverlayVertexOffset(0, 0, -20, 0)"] },
  flip: { ready: ["A_OverlayFlags(0, PSPF_FLIP, true)", "A_OverlayPivot(0, 0.25, 0)", "A_OverlayRotate(0, 30)", "A_OverlayVertexOffset(0, 2, 10, 0)"] },
  relative: { ready: ["A_OverlayRotate(0, 90)", "A_OverlayOffset(0, 20, 10, WOF_RELATIVE|WOF_ADD)"] },
  overlay: { ready: ["A_Overlay(2, \"Over\")"], weaponSprite: "TNT1", over: ["A_OverlayOffset(0, 30, 0, WOF_ADD)", "A_OverlayPivot(0, 1, 1)", "A_OverlayRotate(0, -20)"] },
  translation: { ready: ["A_Overlay(2, \"Over\")"], weaponSprite: "TNT1", over: ["A_OverlayTranslation(0, \"ZxAllRed\")"] },
};

export const decorate = (c) => {
  const sprite = c.weaponSprite || "ZXOV";
  const over = c.over ? ["\tOver:", "\t\tZXOV A 0", ...c.over.map((a) => `\t\tZXOV A 0 ${a}`), "\tOverHeld:", "\t\tZXOV A 1", "\t\tLoop"] : [];
  return `actor ZxOverGun : Weapon
{
	Weapon.SelectionOrder 1
	Weapon.AmmoUse 0
	+WEAPON.NOAUTOAIM
	States
	{
	Ready:
		${sprite} A 0
${c.ready.map((a) => `\t\t${sprite} A 0 ${a}\n`).join("")}	ReadyHeld:
		${sprite} A 1 A_WeaponReady
		Loop
	Deselect:
		${sprite} A 1 A_Lower
		Loop
	Select:
		${sprite} A 1 A_Raise
		Loop
	Fire:
		${sprite} A 1
		Goto ReadyHeld
${over.join("\n")}
	}
}
actor ZxOverPlayer : DoomPlayer
{
	Player.StartItem "ZxOverGun"
}
`;
};

export const MAPINFO = 'gameinfo\n{\n\tplayerclasses = "ZxOverPlayer"\n}\n';
// [Doruk-Aksoy] Every palette index to the Doom palette's red, so the translated layer draws red whatever its colours.
export const TRNSLATE = 'ZxAllRed = "0:255=176:176"\n';

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildOverlayPk3(c) {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: decorate(c) },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "trnslate.txt", data: TRNSLATE },
    { name: "sprites/ZXOVA0.png", data: frame() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The bottom-left corner's fullscreen HUD (health icon and number), which each engine draws its own way, is left out.
export const inHud = (x, y, img) => x < img.w * 0.3 && y > img.h * 0.88;

// [Doruk-Aksoy] Each of magenta, green and red: its pixel count over the picture's, and its centre as shares of the width and height.
export function measure(img) {
  const acc = { M: [0, 0, 0], G: [0, 0, 0], R: [0, 0, 0] };
  for (let y = 0; y < img.h; y++)
    for (let x = 0; x < img.w; x++) {
      if (inHud(x, y, img)) continue;
      const c = colourOf(px(img, x, y));
      if (c in acc) { acc[c][0]++; acc[c][1] += x; acc[c][2] += y; }
    }
  const area = img.w * img.h;
  return Object.fromEntries(Object.entries(acc).map(([c, [n, sx, sy]]) => [c, n ? { share: n / area, x: sx / n / img.w, y: sy / n / img.h } : { share: 0 }]));
}

// [Doruk-Aksoy] What differs between ours and UZDoom's measures, or null: each colour shown in one must show in the other, within 15% of its count and 0.02 of its centre.
export function measureFault(ours, uz) {
  const off = [];
  const shown = (m) => m.share > 0.0005;
  for (const c of Object.keys(uz)) {
    const a = ours[c], b = uz[c];
    if (shown(a) !== shown(b)) { off.push(`${c} ${shown(a) ? "shown" : "missing"}, UZDoom's ${shown(b) ? "shown" : "missing"}`); continue; }
    if (!shown(b)) continue;
    if (Math.abs(a.share / b.share - 1) > 0.15) off.push(`${c} covers ${(a.share * 100).toFixed(2)}%, UZDoom's ${(b.share * 100).toFixed(2)}%`);
    if (Math.abs(a.x - b.x) > 0.02 || Math.abs(a.y - b.y) > 0.02) off.push(`${c} centred at ${a.x.toFixed(3)},${a.y.toFixed(3)}, UZDoom's ${b.x.toFixed(3)},${b.y.toFixed(3)}`);
  }
  return off.length ? off.join("; ") : null;
}

const fmt = (m) => Object.entries(m).filter(([, v]) => v.share).map(([c, v]) => `${c} ${(v.share * 100).toFixed(2)}%@${v.x.toFixed(3)},${v.y.toFixed(3)}`).join(" ") || "nothing";

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const only = flag("--only") ? flag("--only").split(",") : null;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "overlayparity-"));
  let failed = 0;
  for (const [name, c] of Object.entries(CASES)) {
    if (only && !only.includes(name)) continue;
    const file = path.join(out, `overlay-${name}.pk3`);
    fs.writeFileSync(file, buildOverlayPk3(c));
    const uz = measure(decodePNG(uzdoomShot(file, "MAP01", path.join(out, name), parityUzdoomBackend(args), WEAPON_CVARS)));
    console.log(`${name}\n  ${"UZDoom".padEnd(8)} ${fmt(uz)}`);
    if (!uz.M.share && !uz.G.share && !uz.R.share) { console.log("  UZDoom drew no weapon"); failed++; continue; }
    for (const api of parityApis(args)) {
      const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: `overlay_${name}`, api, cvars: WEAPON_CVARS });
      const ours = measure(decodePNG(shot));
      const fault = measureFault(ours, uz);
      console.log(`  ${api.padEnd(8)} ${fmt(ours)}  ${fault ? `WRONG: ${fault} (${shot})` : "ok"}`);
      failed += fault ? 1 : 0;
    }
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} wrong; shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
