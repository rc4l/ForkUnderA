// [Doruk-Aksoy] A_SprayDecal parity with UZDoom: three unseen sprayers 100 units from a grey wall spray a scorch, one level, one pitched 10 degrees
// [Doruk-Aksoy] down and one whose 50-unit reach falls short; each third of the picture must show a mark where UZDoom's does, at the same height.
// usage: node uzdoom/spraydecalparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";

export const WALL_Y = 512, SPRAYER_Y = WALL_Y - 100, PLAYER = { x: 512, y: 128 };
// [Doruk-Aksoy] Left to right on the picture, one to each third.
export const SPRAYERS = [
  { cls: "ZxSprayLevel", num: 20361, x: 362, pitch: 0, dist: null, marks: true },
  { cls: "ZxSprayDown", num: 20362, x: 512, pitch: 10, dist: null, marks: true },
  { cls: "ZxSprayShort", num: 20363, x: 662, pitch: 0, dist: 50, marks: false },
];
// [Doruk-Aksoy] A third with fewer dark pixels holds no mark, and two marks' heights may differ by this many pixels.
export const MIN_MARK = 20, HEIGHT_SLACK = 6;

// [Doruk-Aksoy] A sprayer 64 tall, so it sprays from 32 up, turned north and pitched a tic in, since a first state's action never runs.
export function sprayerDecorate(s) {
  return [`actor ${s.cls} ${s.num}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1",
    "\t\tTNT1 A 0 A_SetAngle(90)", `\t\tTNT1 A 0 A_SetPitch(${s.pitch})`, `\t\tTNT1 A -1 A_SprayDecal("Scorch"${s.dist === null ? "" : `, ${s.dist}`})`, "\t\tStop", "\t}", "}", ""].join("\n");
}

export function buildSprayMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, WALL_Y, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  for (const s of SPRAYERS) m.thing({ x: s.x, y: SPRAYER_Y, angle: 90, type: s.num });
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 90, type: 1 });
  return m;
}

export function buildSprayPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSprayMap())) },
    { name: "decorate.txt", data: SPRAYERS.map(sprayerDecorate).join("\n") },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Each third of a picture's dark pixels: how many, and their mean row.
export function marksOf(img, dark = 64) {
  const thirds = [0, 1, 2].map(() => ({ count: 0, rows: 0 }));
  for (let y = 0; y < img.h; y++)
    for (let x = 0; x < img.w; x++) {
      const [r, g, b] = px(img, x, y);
      if ((r + g + b) / 3 >= dark) continue;
      const t = thirds[Math.min(2, Math.floor((3 * x) / img.w))];
      t.count++;
      t.rows += y;
    }
  return thirds.map((t) => ({ count: t.count, y: t.count ? t.rows / t.count : null }));
}

// [Doruk-Aksoy] What is wrong with UZDoom's marks against the sprayers, and with ours against UZDoom's.
export function sprayFaults(uz, ours = null) {
  const faults = [];
  SPRAYERS.forEach((s, i) => {
    const seen = uz[i].count >= MIN_MARK;
    if (!ours) {
      if (seen !== s.marks) faults.push(`${s.cls}: UZDoom ${seen ? "marks" : "leaves no mark"}`);
      return;
    }
    const mine = ours[i].count >= MIN_MARK;
    if (mine !== seen) faults.push(`${s.cls}: ${mine ? "a mark" : "no mark"} where UZDoom has ${seen ? "one" : "none"}`);
    else if (seen && Math.abs(ours[i].y - uz[i].y) > HEIGHT_SLACK) faults.push(`${s.cls}: mark at row ${ours[i].y.toFixed(1)}, UZDoom's at ${uz[i].y.toFixed(1)}`);
  });
  if (!ours && uz[0].y !== null && uz[1].y !== null && !(uz[1].y > uz[0].y)) faults.push("UZDoom's pitched mark is not below its level one");
  return faults;
}

const line = (who, marks) => `  ${who.padEnd(8)} ${marks.map((m) => (m.count >= MIN_MARK ? `row ${m.y.toFixed(1)}` : "none")).join(", ")}`;

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const args = process.argv.slice(2);
  const port = Number(args.includes("--port") ? args[args.indexOf("--port") + 1] : 0) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "spraydecal-"));
  const file = path.join(out, "spraydecal.pk3");
  fs.writeFileSync(file, buildSprayPk3());
  const uz = marksOf(decodePNG(uzdoomShot(file, "MAP01", out, parityUzdoomBackend(args))));
  let faults = sprayFaults(uz);
  console.log(`MAP01 A_SprayDecal's marks: level, pitched down, out of reach\n${line("UZDoom", uz)}${faults.length ? `  UNEXPECTED: ${faults.join("; ")}` : ""}`);
  let failed = faults.length ? 1 : 0;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "spraydecal", api });
    const ours = marksOf(decodePNG(shot));
    faults = sprayFaults(uz, ours);
    console.log(`${line(api, ours)}  ${faults.length ? `MISMATCH: ${faults.join("; ")} (${shot})` : "ok"}`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} mismatch(es); shots in ${out}`);
  process.exit(failed ? 1 : 0);
}
