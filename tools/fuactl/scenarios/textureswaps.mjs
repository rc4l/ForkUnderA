// [Doruk-Aksoy] Walls and a see-through grate a script gives another texture every other tic: exit 0 when each swap changes the surface where it lies and the picture after the last is the one fua_mesh_rebuild draws.
// [Doruk-Aksoy] Each swap left the old copy behind and put a new one on the end, until the whole level was made again: a 400 ms frame every 47 s in Ar Luminae's boss arena.
//
// usage:  node scenarios/textureswaps.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { AcsScript, acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const ACS_TERMINATE = 82, WALLS = 1, GRATE = 2, MID = 1;
const STRINGS = ["STARTAN2", "COMPBLUE", "MIDGRATE", "MIDBARS3"];
const swap = (k) => [[WALLS, k], [GRATE, 2 + k]].flatMap(([id, s]) => [0, 1].flatMap((side) => (id === WALLS && side ? [] : [PCD.PUSHNUMBER, id, PCD.PUSHNUMBER, side, PCD.PUSHNUMBER, MID, PCD.PUSHNUMBER, s, PCD.SETLINETEXTURE])));

// [Doruk-Aksoy] Script 1 swaps for good, 2 stops it on the second textures, 3 puts the first ones back.
const SCRIPTS = [
  { number: 1, open: true, code: (at) => new AcsScript().emit(...callSpecial(SPECIAL.TranslucentLine, [GRATE, 160, 0])).label("again").emit(...swap(1), PCD.DELAYDIRECT, 2, ...swap(0), PCD.DELAYDIRECT, 2).jump(PCD.GOTO, "again").words(at) },
  { number: 2, open: false, code: [...callSpecial(ACS_TERMINATE, [1, 0]), PCD.DELAYDIRECT, 1, ...swap(1), PCD.TERMINATE] },
  { number: 3, open: false, code: [...swap(0), PCD.TERMINATE] },
];

// [Doruk-Aksoy] A hall whose walls swap, a pool across it edged by the grate.
export function buildTextureSwapsWad() {
  const m = new UdmfMap(), flats = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 200 };
  const hall = m.room(0, 0, 512, 512, flats, () => ({ side: { texturemiddle: "STARTAN2" }, line: { id: WALLS } }));
  const grate = () => ({ texturemiddle: "MIDGRATE" });
  m.block(160, 256, 352, 352, flats, hall, grate, grate, () => ({ id: GRATE }));
  m.thing({ x: 256, y: 48, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) }));
}

// [Doruk-Aksoy] fua_dg_dynstats's appends and whole-level rebuilds since load, null when it printed neither.
export function parseAppends(text) {
  const a = /(\d+) appends \(/.exec(text || ""), r = /geometry: (\d+) scene rebuilds since load/.exec(text || "");
  return a && r ? { appends: Number(a[1]), rebuilds: Number(r[1]) } : null;
}

export const SAME = 3, CHANGED = 5;

// [Doruk-Aksoy] `before` and `after` a run of swaps, `stale` the last picture against the one made again, `shown` how far apart the two textures' pictures are.
export function judgeSwaps(label, { before, after, stale, shown }) {
  const fail = (why) => ({ line: `FAIL ${label}: ${why}`, failed: 1 });
  if (!before || !after) return fail("no fua_dg_dynstats counters");
  if (!(shown >= CHANGED)) return fail(`the two textures look alike (${shown}), so the test proves nothing`);
  if (after.rebuilds !== before.rebuilds) return fail(`${after.rebuilds - before.rebuilds} whole-level rebuild(s) while textures swapped`);
  if (after.appends !== before.appends) return fail(`${after.appends - before.appends} copies put on the end while the same surfaces swapped`);
  if (!(stale <= SAME)) return fail(`the last swap shows ${stale.toFixed(1)} off the level made again`);
  return { line: `PASS ${label}: every swap changed its surface where it lies, and the last shows (${stale.toFixed(1)} off the level made again, of a change of ${shown.toFixed(1)})`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const outDir = tempDir("textureswaps-"), stats = async () => parseAppends(await cap.exec(c, "fua_dg_dynstats", { quietMs: 400 }));
  const shot = async (name) => { const f = await captureVulkan(c, path.join(outDir, `${name}.png`)); return f ? decodePNG(f) : null; };
  const diff = (a, b) => (a && b ? boxDiffMax(a, b, [0, 0.12, 1, 0.86]) : NaN);
  await c.rpc("player.setpos", { x: 256, y: 48, z: 0, angle: 90, pitch: 0 });
  await cap.exec(c, "cl_capfps 1");
  await cap.waitTics(c, 70);
  const before = await stats();
  await cap.waitTics(c, 140);
  const after = await stats();
  await cap.send(c, "puke 2");
  await cap.waitTics(c, 12);
  const last = await shot("last");
  await cap.exec(c, "fua_mesh_rebuild", { quietMs: 120, maxMs: 20000, until: /built from the map/ });
  await cap.sleep(300);
  const again = await shot("again");
  await cap.send(c, "puke 3");
  await cap.waitTics(c, 12);
  const first = await shot("first");
  return judgeSwaps(label, { before, after, stale: diff(last, again), shown: diff(again, first) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "textureswaps", wad: buildTextureSwapsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
