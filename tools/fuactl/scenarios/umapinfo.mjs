// [rc4l] UMAPINFO (features/umapinfo): exit 0 when a pk3's UMAPINFO names its maps, adds a map no MAPINFO knows, sends the secret exit and a boss action's exit where it says, in ours and, with --uzdoom, in UZDoom.
//
// usage:  node scenarios/umapinfo.mjs [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [rc4l] MAP01's boss action exits to MAP03 when its Mancubus dies, and its secret exit leads to MAP04, a map only UMAPINFO defines.
export const UMAPINFO = `// [rc4l] Every key the scenario judges, plus ones it only needs read past.
map MAP01
{
	levelname = "Umap Entry"
	label = "U1"
	next = "MAP03"
	nextsecret = "MAP04"
	nointermission = true
	bossaction = Fatso, 11, 0
	partime = 77
	futurekey = 1, "two", three
}

map MAP03
{
	levelname = "Umap Third"
}

map MAP04
{
	levelname = "Umap New"
	intertext = "Never shown", "by nextmap"
}
`;

// [rc4l] The banners each engine logs as it enters a map, in the order the steps reach them.
export const BANNERS = ["MAP01 - Umap Entry", "MAP04 - Umap New", "MAP01 - Umap Entry", "MAP03 - Umap Third"];

// [rc4l] A room with the player, and a closed room beside it whose Mancubus never sees them.
function level(withBoss) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, WALL);
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  if (withBoss) {
    m.room(1024, 0, 1536, 512, ROOM, WALL);
    m.thing({ x: 1280, y: 256, angle: 0, type: THING.Fatso });
  }
  return m;
}

export function buildUmapinfoPk3() {
  return pk3([
    ...["MAP01", "MAP02", "MAP03", "MAP04"].map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, level(name === "MAP01"))) })),
    { name: "umapinfo.txt", data: UMAPINFO },
  ]);
}

// [rc4l] What is wrong with a log: each banner in BANNERS found after the one before it, in any case since ours logs the map name as it was typed.
export function judgeBanners(log) {
  const text = String(log).replace(/\x1c./g, "").toUpperCase();
  let at = 0;
  for (const banner of BANNERS) {
    const found = text.indexOf(banner.toUpperCase(), at);
    if (found < 0) return [`never logged "${banner}" after the ones before it`];
    at = found + banner.length;
  }
  return [];
}

// [rc4l] How long a Mancubus takes to fall and run A_BossDeath, with room to spare.
const DEATH_TICS = 210;

async function waitForMap(c, map, timeoutMs = 20000) {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    const t = await c.rpc("sim.tic", {}).catch(() => null);
    if (t && t.inlevel && t.map === map) return true;
    await cap.sleep(200);
  }
  return false;
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "god");
  await cap.exec(c, "nextsecret");
  const reachedNew = await waitForMap(c, "MAP04");
  await cap.exec(c, "map MAP01");
  await waitForMap(c, "MAP01");
  await cap.waitTics(c, 10);
  await cap.exec(c, "god");
  await cap.exec(c, "kill monsters");
  const reachedThird = await waitForMap(c, "MAP03", 30000);
  await cap.waitTics(c, 5);
  const faults = judgeBanners(fs.existsSync(inst.log) ? fs.readFileSync(inst.log, "utf8") : "");
  if (!reachedNew) faults.push("nextsecret never reached MAP04");
  if (!reachedThird) faults.push("the Mancubus's death never reached MAP03");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: UMAPINFO's names, new map, secret exit and boss action all held`, failed: 0 };
}

// [rc4l] The same steps in UZDoom, judged by its log since no rpc reaches it.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "umapinfo-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "umapinfo.pk3");
  fs.writeFileSync(file, buildUmapinfoPk3());
  // [rc4l] The steps judgeLaunch takes: the secret exit's map, then MAP01 again with its Mancubus killed.
  const chain = `wait 35;god;nextsecret;wait 70;map MAP01;wait 35;god;kill monsters;wait ${DEATH_TICS};quit`;
  const faults = judgeBanners(run({ pk3: file, map: "MAP01", chain, dir: path.join(dir, "run"), timeoutMs: 90000 }));
  return { line: faults.length ? `FAIL uzdoom: ${faults.join("; ")}` : "PASS uzdoom: UMAPINFO's names, new map, secret exit and boss action all held", failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "umapinfo", wad: buildUmapinfoPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
}
