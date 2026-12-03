// [Doruk-Aksoy] DSDHacked classes and frames across a restart: exit 0 when a DeHackEd thing past the DEHEXTRA things pool (so its class is made
// at run time), standing on a frame past the frame pool, is there, drawn right and summoned by name after each of two wad_reloads, which free every run-time
// class, offline; and on a server and its clients before any.
//
// usage:  node scenarios/mbfdehrestart.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { slashed } from "../src/launch.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] Thing 600 lies past the pool's Deh_Actor_499, so the patch makes Deh_Actor_599; frame 20000 lies past DEHSUPP's 15999.
export const THING_CLASS = "Deh_Actor_599", THING_SPRITE = "BAL1C", RELOADS = 2;
const BAL1 = 18;

export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 600", "ID # = 20398", "Bits = SOLID", `Width = ${20 * 65536}`, `Height = ${56 * 65536}`, "Initial frame = 20000", "",
  "Frame 20000", `Sprite number = ${BAL1}`, "Sprite subnumber = 2", "Duration = -1", "Next frame = 20000", "",
].join("\n");

export function buildRestartMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 512, y: 768, angle: 0, type: 20398 });
  return m;
}

export function buildRestartPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRestartMap())) },
    { name: "dehacked.txt", data: DEHACKED },
  ]);
}

// [Doruk-Aksoy] Where the patched thing is missing or misdrawn on one instance, or does not number `count` (the map's and a summoned one).
export function judgeThing(rows, when, count = 0) {
  const copies = rows.filter((r) => r.c === THING_CLASS);
  if (!copies.length) return [`${when}: no ${THING_CLASS}`];
  const faults = copies.filter((r) => r.sprite !== THING_SPRITE).map((r) => `${when}: ${THING_CLASS} draws ${r.sprite}, not ${THING_SPRITE}`);
  if (count && copies.length !== count) faults.push(`${when}: ${copies.length} ${THING_CLASS}, not ${count}, so summoning it by name failed`);
  return faults;
}

// [Doruk-Aksoy] The command that reloads the same IWAD with `wads` straight into MAP01.
export function reloadCommand(wads) {
  return `wad_reload - ${wads.map(slashed).join(" ")} map=MAP01`;
}

// [Doruk-Aksoy] The set each reload asks for: the same set only changes the map, so reload 1 adds an extra pk3 and reload 2 drops it, each a real restart.
export function reloadSets(wadPath, extraPath) {
  return [[wadPath, extraPath], [wadPath]];
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows, exec = (cc, text) => cap.exec(cc, text, { quietMs: 600 }), sleep = cap.sleep, waitInLevel = cap.waitInLevel,
    extraPath = path.join(os.tmpdir(), "fua-mbfdehrestart-extra.pk3"), write = fs.writeFileSync } = deps;
  write(extraPath, pk3([{ name: "zxrestart.txt", data: "a second file, so the reload changes the set\n" }]));
  await waitTics(c, 10);
  const faults = judgeThing(await rows(c), "at map start");
  const sets = reloadSets(files.wadPath, extraPath);
  for (let i = 1; i <= RELOADS; i++) {
    await exec(c, reloadCommand(sets[i - 1]));
    await sleep(3000);
    await waitInLevel(c);
    // [Doruk-Aksoy] Summoned by name, which a class freed by the restart and still cached no longer answers to.
    await exec(c, `summon ${THING_CLASS}`);
    await waitTics(c, 10);
    faults.push(...judgeThing(await rows(c), `after reload ${i}`, 2));
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the run-time class and its frame came back after each of ${RELOADS} reloads`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(set.server.c, 10);
  const faults = judgeThing(await rows(set.server.c), "the server");
  for (const m of set.clients) faults.push(...judgeThing(await rows(m.c, { mirrors: 1 }), who(m)));
  return result(label, faults, "the server and every client hold the run-time class on its frame");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehrestart", wad: buildRestartPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
