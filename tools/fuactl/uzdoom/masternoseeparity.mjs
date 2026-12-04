// [Doruk-Aksoy] MASTERNOSEE parity with UZDoom: three sprites before the player, read by colour left to right: red with the player as its master,
// yellow with the flag and the player as its master (hidden from the player's own view), and blue with the flag and no master (shown).
// usage: node uzdoom/masternoseeparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { COLOURS } from "./flipparity.mjs";
import { readColours } from "./mirrorlightparity.mjs";

const W = 48, H = 64;
const solid = (rgb) => { const b = Buffer.alloc(W * H * 3); for (let i = 0; i < W * H; i++) b.set(rgb, i * 3); return encodePNG(W, H, b, { grab: [W / 2, H] }); };

// [Doruk-Aksoy] Each sprite: its class, sprite, colour, whether it hides from its master's view, and whether the player becomes its master.
export const ACTORS = [
  { cls: "ZxMasterPlain", sprite: "ZXNR", colour: "R", noSee: false, mastered: true },
  { cls: "ZxMasterHidden", sprite: "ZXNY", colour: "Y", noSee: true, mastered: true },
  { cls: "ZxMasterless", sprite: "ZXNB", colour: "B", noSee: true, mastered: false },
];
export const EXPECTED = ACTORS.filter((a) => !(a.noSee && a.mastered)).map((a) => a.colour).join("");

// [Doruk-Aksoy] A tic in, once the player has spawned, a mastered sprite takes player 1 as its master.
export const actorDef = (a, num) => [`actor ${a.cls} ${num}`, "{", "\tRadius 16", "\tHeight 64", "\tScale 2", "\t+NOGRAVITY", "\t+NOINTERACTION",
  ...(a.noSee ? ["\t+MASTERNOSEE"] : []), "\tStates", "\t{", "\tSpawn:", `\t\t${a.sprite} A 1`,
  ...(a.mastered ? [`\t\t${a.sprite} A 0 A_TransferPointer(AAPTR_DEFAULT, AAPTR_DEFAULT, AAPTR_PLAYER1, AAPTR_MASTER)`] : []),
  `\t\t${a.sprite} A -1`, "\t\tStop", "\t}", "}"].join("\n");

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: 352 + 160 * i, y: 640, angle: 270, type: 20290 + i }));
  m.thing({ x: 512, y: 300, angle: 90, type: 1 });
  return m;
}

export function buildMasterNoSeePk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: ACTORS.map((a, i) => actorDef(a, 20290 + i)).join("\n") + "\n" },
    ...ACTORS.map((a) => ({ name: `sprites/${a.sprite}A0.png`, data: solid(COLOURS[a.colour]) })),
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "masternoseeparity-"));
  const file = path.join(out, "masternoseeparity.pk3");
  fs.writeFileSync(file, buildMasterNoSeePk3());
  let failed = 0;
  const uz = readColours(decodePNG(uzdoomShot(file, "MAP01", out, parityUzdoomBackend(args))));
  const uzOk = uz === EXPECTED;
  console.log(`MAP01 MASTERNOSEE hides only the sprite whose master is the viewer (want ${EXPECTED})\n  ${"UZDoom".padEnd(8)} ${uz}${uzOk ? "" : "  UNEXPECTED"}`);
  failed += uzOk ? 0 : 1;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "masternosee", api });
    const ours = readColours(decodePNG(shot));
    const ok = ours === uz;
    console.log(`  ${api.padEnd(8)} ${ours}  ${ok ? "ok" : `MISMATCH (${shot})`}`);
    failed += ok ? 0 : 1;
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} mismatch(es); shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
