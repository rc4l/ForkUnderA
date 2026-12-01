// [Doruk-Aksoy] What destructible geometry costs explosions (features/destructible): 350 A_Explode blasts a second among 2,304 pillar lines on three maps in one session, a
// map with no destructible part, one with a single damageable line far from every blast, and one whose every pillar line is damageable; prints each map's game-thread
// thinker time a tic and its geometry pass's, at 35 frames a second so a frame holds a tic, and exits 0 when the map with none never entered the pass.
//
// usage:  node scenarios/destructiblecost.mjs [--port 7890] [--seconds 4]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { DECORATE, STRINGS } from "./destructible.mjs";

const PCD_SPAWN = 149;
const S_BLAST = STRINGS.indexOf("ZxBlast");
const FIELD = 3072, STEP = 128, PILLAR = 32;
export const MAPS = [
  { map: "MAP01", name: "no destructible part" },
  { map: "MAP02", name: "one damageable line far from the blasts", far: true },
  { map: "MAP03", name: "every pillar line damageable", pillars: true },
];
// [Doruk-Aksoy] A second's blasts, ten a tic, spread over the field by a fixed walk so every run spawns the same.
export const BLASTS_PER_TIC = 10, TICS = 35;
export function blastSpots() {
  const spots = [];
  for (let n = 0; n < BLASTS_PER_TIC * TICS; n++) spots.push([96 + ((n * 389) % (FIELD - 192)), 96 + ((n * 977 + 211) % (FIELD - 192))]);
  return spots;
}

export function buildCostMap(variant) {
  const m = new UdmfMap();
  const plain = { texturemiddle: "STARTAN2" };
  const room = m.room(0, 0, FIELD, FIELD, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    (edge) => variant.far && edge === "north" ? { side: plain, line: { health: 100000 } } : { side: plain });
  const edge = { texturetop: "STARTAN2", texturebottom: "STARTAN2", texturemiddle: "-" };
  for (let x = STEP; x < FIELD - STEP / 2; x += STEP)
    for (let y = STEP; y < FIELD - STEP / 2; y += STEP)
      m.block(x, y, x + PILLAR, y + PILLAR, { heightfloor: 0, heightceiling: 0, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, room,
        () => edge, () => edge, () => (variant.pillars ? { health: 100000 } : {}));
  m.thing({ x: 48, y: 48, angle: 45, type: 1 });
  return m;
}

// [Doruk-Aksoy] An OPEN script spawning a second's blasts, ten a tic, over and over.
export function buildBlastScript() {
  const code = [];
  blastSpots().forEach(([x, y], n) => {
    code.push(PCD.PUSHNUMBER, S_BLAST, PCD.PUSHNUMBER, x * 65536, PCD.PUSHNUMBER, y * 65536, PCD.PUSHNUMBER, 32 * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
      PCD_SPAWN, PCD.DROP);
    if (n % BLASTS_PER_TIC === BLASTS_PER_TIC - 1) code.push(PCD.DELAYDIRECT, 1);
  });
  // [Doruk-Aksoy] Back to the script's first word; GOTO takes a byte offset into the BEHAVIOR lump, which acsScripts places the code at 8.
  code.push(PCD.GOTO, 8, PCD.TERMINATE);
  return code;
}

export function buildCostWad() {
  const behavior = acsScripts([{ code: buildBlastScript(), type: SCRIPT.OPEN, number: 1 }], STRINGS);
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") }, ...MAPS.flatMap((v) => mapLumps(v.map, buildCostMap(v), { behavior }))]);
}

// [Doruk-Aksoy] A stats row's mean milliseconds a frame, 0 where the counter was never made.
export function meanMs(stats, name) {
  const row = (Array.isArray(stats) ? stats : []).find((r) => r.name === name);
  return row ? Number(row.mean) : 0;
}

async function main(args) {
  const { withLockedInstance } = await import("../src/play.mjs");
  const { FREEDOOM2, MUTE } = await import("../src/template.mjs");
  const cap = await import("../src/capture.mjs");
  const telemetry = await import("../src/telemetry.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7890;
  const seconds = Number(flag("--seconds")) || 8;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "destructiblecost-"));
  const file = path.join(dir, "cost.wad");
  fs.writeFileSync(file, buildCostWad());
  const rows = [];
  await withLockedInstance({ port, map: MAPS[0].map, iwad: FREEDOOM2, file, api: "vulkan", extra: { ...MUTE, vid_fps: 1, vid_maxfps: TICS } }, async (c) => {
    for (const v of MAPS) {
      if (v !== MAPS[0]) await cap.exec(c, `map ${v.map}`, cap.SLOW_COMMAND);
      await cap.waitTics(c, 70);
      await cap.sleep(seconds * 1000);
      const stats = telemetry.parseConsoleJson(await telemetry.execSlow(c, telemetry.consoleTextFor("stats", ["sim/"], { json: true })));
      rows.push({ v, stats });
    }
  });
  fs.writeFileSync(path.join(dir, "stats.json"), JSON.stringify(rows.map((r) => ({ map: r.v.map, stats: r.stats })), null, 1));
  let ok = true;
  for (const { v, stats } of rows) {
    // [Doruk-Aksoy] At 35 frames a second each frame holds a tic, so a frame's mean is a tic's: ten blasts' worth.
    const thinkers = meanMs(stats, "sim/thinkers"), geometry = meanMs(stats, "sim/destructible_radius");
    console.log(`${v.map} ${v.name}: thinkers ${thinkers.toFixed(4)} ms a tic, the geometry pass ${geometry.toFixed(4)} ms a tic (${(1000 * geometry / BLASTS_PER_TIC).toFixed(2)} us a blast)`);
    if (!v.far && !v.pillars && geometry !== 0) ok = false;
  }
  console.log(`${ok ? "PASS" : "FAIL"}: the map with no destructible part ${ok ? "never entered" : "entered"} the geometry pass (stats in ${dir})`);
  return ok ? 0 : 1;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
