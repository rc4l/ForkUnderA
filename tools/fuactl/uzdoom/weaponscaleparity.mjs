// [Doruk-Aksoy] Weapon.WeaponScaleX/Y parity with UZDoom: the player holds a weapon whose ready frame is a magenta block, once at WeaponScaleX 2 and once unscaled.
// [Doruk-Aksoy] The scaled block must draw twice as wide and as tall, and each width must match UZDoom's.
// usage: node uzdoom/weaponscaleparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { COLOURS } from "./flipparity.mjs";
import { hueOf } from "./althudiconparity.mjs";

const W = 64, H = 32;
// [Doruk-Aksoy] The ready frame, offset to sit about the screen's middle, low on the view.
const frame = () => { const b = Buffer.alloc(W * H * 3); for (let i = 0; i < W * H; i++) b.set(COLOURS.M, i * 3); return encodePNG(W, H, b, { grab: [-128, -110] }); };

// [Doruk-Aksoy] Each case: its WeaponScaleX and WeaponScaleY lines, or none for the default 1.0 by 1.2.
export const CASES = { scaled: [2, 2.4], plain: null };

export const decorate = (scale) => `actor ZxScaleGun : Weapon
{
	Weapon.SelectionOrder 1
	Weapon.AmmoUse 0
${scale ? `\tWeapon.WeaponScaleX ${scale[0]}\n\tWeapon.WeaponScaleY ${scale[1]}\n` : ""}	+WEAPON.NOAUTOAIM
	States
	{
	Ready:
		ZXWS A 1 A_WeaponReady
		Loop
	Deselect:
		ZXWS A 1 A_Lower
		Loop
	Select:
		ZXWS A 1 A_Raise
		Loop
	Fire:
		ZXWS A 1
		Goto Ready
	}
}
actor ZxScalePlayer : DoomPlayer
{
	Player.StartItem "ZxScaleGun"
}
`;

export const MAPINFO = 'gameinfo\n{\n\tplayerclasses = "ZxScalePlayer"\n}\n';

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildWeaponScalePk3(scale) {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: decorate(scale) },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "sprites/ZXWSA0.png", data: frame() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The magenta block's size as shares of the picture: its widest row over the width, its tallest column over the height.
export function blockSize(img) {
  let wide = 0, tall = 0;
  const cols = new Array(img.w).fill(0);
  for (let y = 0; y < img.h; y++) {
    let n = 0;
    for (let x = 0; x < img.w; x++) if (hueOf(px(img, x, y)) === "M") { n++; cols[x]++; }
    wide = Math.max(wide, n);
  }
  for (const c of cols) tall = Math.max(tall, c);
  return { w: wide / img.w, h: tall / img.h };
}

// [Doruk-Aksoy] What is wrong with one engine's two sizes, or null: the scaled block must be twice the plain one each way, within 10%.
export function scaleFault(scaled, plain) {
  if (!scaled.w || !plain.w) return `the weapon is missing (${scaled.w}, ${plain.w})`;
  const rx = scaled.w / plain.w, ry = scaled.h / plain.h;
  return Math.abs(rx / 2 - 1) <= 0.1 && Math.abs(ry / 2 - 1) <= 0.1 ? null : `the scaled weapon is ${rx.toFixed(2)} by ${ry.toFixed(2)} times the plain one, not 2 by 2`;
}

// [Doruk-Aksoy] The weapon drawn, the HUD out of the way.
export const WEAPON_CVARS = { r_drawplayersprites: 1, screenblocks: 11 };

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "weaponscaleparity-"));
  const files = Object.fromEntries(Object.entries(CASES).map(([name, scale]) => {
    const file = path.join(out, `weaponscale-${name}.pk3`);
    fs.writeFileSync(file, buildWeaponScalePk3(scale));
    return [name, file];
  }));
  let failed = 0;
  const fmt = (s) => `${s.w.toFixed(3)}x${s.h.toFixed(3)}`;
  const judge = (who, { scaled, plain }, uz) => {
    const off = (a, b) => Math.abs(a.w / b.w - 1) > 0.1 || Math.abs(a.h / b.h - 1) > 0.1;
    const fault = scaleFault(scaled, plain) || (uz && (off(scaled, uz.scaled) || off(plain, uz.plain)) ? `UZDoom's are ${fmt(uz.scaled)} and ${fmt(uz.plain)}` : null);
    console.log(`  ${who.padEnd(8)} scaled ${fmt(scaled)}, plain ${fmt(plain)}  ${fault ? `WRONG: ${fault}` : "ok"}`);
    failed += fault ? 1 : 0;
  };
  console.log("WeaponScaleX/Y scale the weapon's layers");
  const uz = {};
  for (const [name, file] of Object.entries(files))
    uz[name] = blockSize(decodePNG(uzdoomShot(file, "MAP01", path.join(out, name), parityUzdoomBackend(args), WEAPON_CVARS)));
  judge("UZDoom", uz, null);
  for (const api of parityApis(args)) {
    const ours = {};
    for (const [name, file] of Object.entries(files))
      ours[name] = blockSize(decodePNG(await oursShot(file, "MAP01", { port, minTic: 35, tag: `weaponscale_${name}`, api, cvars: WEAPON_CVARS })));
    judge(api, ours, uz);
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} wrong; shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
