// [Doruk-Aksoy] +FUA_SMARTCHASE walkers behind a wall that a script slides (features/level-edit), so the gap they knew closes and another opens, then a pillar added and taken away and a 3D floor made and moved, and a teleport line split and made one again: exit 0 when after each the smart chase's links are those a full reading of the level gives, no removed line counts as a teleporter, and the walkers came through the new gap to the player.
//
// usage:  node scenarios/leveleditchase.mjs [port]
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { decorate } from "./smartchase.mjs";
import { judge } from "./leveledit.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const FLOOR = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const WALKERS = 8, ENOUGH = 7;

export function buildMap() {
  const m = new UdmfMap(), hall = m.room(0, 0, 2624, 704, FLOOR, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const skin = () => ({ texturebottom: "STARTAN2" }), solid = { ...FLOOR, heightfloor: 112 };
  // [Doruk-Aksoy] The bar slides 120 north until it would touch the block, from the gap at its north end to one at its south end.
  m.block(1724, 8, 1740, 472, { ...solid, id: 30 }, hall, skin);
  m.block(1724, 600, 1740, 696, solid, hall, skin);
  // [Doruk-Aksoy] One edge of a pad teleports, though to nowhere.
  m.block(64, 600, 128, 664, FLOOR, hall, undefined, undefined, (edge) => (edge === "west" ? { id: 40, special: SPECIAL.Teleport, arg0: 99, playercross: true, monstercross: true, repeatspecial: true } : {}));
  for (let i = 0; i < WALKERS; i++) m.thing({ x: 2200 + (i % 2) * 100, y: 200 + (i >> 1) * 90, angle: 0, type: 20020, id: 100 + i });
  m.thing({ x: 256, y: 352, angle: 0, type: 1 });
  return m;
}

const chase = () => fs.readFileSync(fileURLToPath(new URL("../fixtures/leveledit/chase.o", import.meta.url)));
export const buildPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) }, { name: "acs/chase.o", data: chase() }, { name: "LOADACS.txt", data: "chase\n" },
  { name: "DECORATE", data: decorate("+FUA_SMARTCHASE") }]);

export const WANT = { 950: [["bar", 128], ["done", 1]], 951: [["added", 1], ["done", 1]], 952: [["removed", 1], ["shown", 1], ["done", 1]], 954: [["split", 1], ["done", 1]], 955: [["joined", 1], ["done", 1]] };

// [Doruk-Aksoy] What is wrong with the links, by the tool that reads the whole level beside them.
export function judgeLinks(when, text) {
  const said = /rereads: 0 floors moved, (\d+) readings differ from a whole one, (\d+) numberings/.exec(String(text ?? ""));
  if (!said) return [`${when}: no maps to check (${String(text).trim().slice(-120)})`];
  return Number(said[1]) + Number(said[2]) ? [`${when}: ${said[1]} readings and ${said[2]} numberings of areas are not the level's`] : [];
}

export async function judgeLaunch(c, inst, label, _files, { exec = cap.exec, waitTics = cap.waitTics } = {}) {
  const faults = [], links = async (when) => faults.push(...judgeLinks(when, await exec(c, "fua_dev_smartchase_do check 0", { quietMs: 1500, maxMs: 10000, until: /rereads: .*/ })));
  await exec(c, "notarget");
  await waitTics(c, 70);
  await links("before any change");
  const run = async (script) => faults.push(...judge(script, await exec(c, `puke ${script}`, { quietMs: 5000, maxMs: 15000, until: /GEO done/ }), WANT));
  await run(950);
  await links("after the bar moved");
  await waitTics(c, 45 * 35);
  const there = Number(/GEO there (\d+)/.exec(await exec(c, "puke 953", { quietMs: 1500, maxMs: 8000, until: /GEO done/ }))?.[1] ?? 0);
  if (there < ENOUGH) faults.push(`only ${there} of ${WALKERS} walkers came through the new gap`);
  await run(951);
  await waitTics(c, 70);
  await links("after a pillar was added");
  await run(952);
  await waitTics(c, 20);
  await links("after a 3D floor was made and moved");
  const gates = async (when, want) => {
    const said = /teleport by: (\d+)/.exec(await exec(c, "fua_dev_smartchase_do lines", { quietMs: 1000, maxMs: 8000, until: /teleport by: .*/ }))?.[1];
    if (Number(said) !== want) faults.push(`${when}: ${said ?? "no"} lines teleport, not ${want}`);
  };
  await run(954);
  await waitTics(c, 70);
  await gates("after the teleport line was split", 2);
  await run(955);
  await waitTics(c, 70);
  await gates("after it was one again", 1);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the maps are the level's after a wall slid, sectors came and went and a 3D floor moved, and ${there} of ${WALKERS} walkers found the new gap`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditchase", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, i_timescale: 4 } }], judgeLaunch }), compareEachLaunch);
