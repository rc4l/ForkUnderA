// [Doruk-Aksoy] A save loaded as the engine starts with sv_forcerandomclass on and more than one player class: exit 0 when the saved player is back where they stood, rather than the engine crashing on respawning them before the save's level exists.
//
// usage:  node scenarios/loadforcedclass.mjs
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, mapLumps, pk3, wad } from "../src/udmf.mjs";
import { FREEDOOM2, MUTE, runScenarioIfMain } from "../src/template.mjs";
import { launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { scaled } from "../src/timeouts.mjs";
import * as cap from "../src/capture.mjs";

export const CLASSES = ["ZxForceA", "ZxForceB"];
export const START = { x: 128, y: 64 }, LEFT = { x: 400, y: 300 };
// [Doruk-Aksoy] How near the restored player must stand to where the game was saved.
export const STOOD_WITHIN = 2;

export function buildForcedClassPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ ...START, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: CLASSES.map((c) => `actor ${c} : DoomPlayer { Player.DisplayName "${c}" }\n`).join("") },
    { name: "keyconf.txt", data: ["clearplayerclasses", ...CLASSES.map((c) => `addplayerclass ${c}`)].join("\n") + "\n" },
  ]);
}

// [Doruk-Aksoy] What is wrong with the player after the load: the engine went away, or they stand elsewhere than they saved.
export function judgeLoaded(loaded, saved) {
  if (!loaded) return ["the engine never came up in the saved level"];
  const apart = Math.hypot(loaded.x - saved.x, loaded.y - saved.y);
  return apart <= STOOD_WITHIN ? [] : [`the player stands ${apart.toFixed(1)} units from where the game was saved`];
}

export async function compareForcedClass({ port = 7796, engine } = {}, deps = {}) {
  const { launch = launchInstance, stop = stopInstance, connect = attach, waitInLevel = cap.waitInLevel, waitTics = cap.waitTics, exec = cap.exec } = deps;
  const dir = tempDir("fua-loadforcedclass-");
  const file = path.join(dir, "loadforcedclass.pk3");
  fs.writeFileSync(file, buildForcedClassPk3());
  const save = path.join(dir, "forced.zds").replace(/\\/g, "/");
  const run = async (opts, body) => {
    const inst = await launch({ engine, port, iwad: FREEDOOM2, extraArgs: ["-file", file], cvars: { ...MUTE, fua_render_in_background: 1, playerclass: CLASSES[1], sv_forcerandomclass: 1 }, ...opts });
    let c = null;
    try { c = await connect(inst); return await body(c); } finally { if (c) c.close(); await stop(inst); }
  };
  const saved = await run({ map: "MAP01" }, async (c) => {
    await waitInLevel(c);
    await exec(c, `warp ${LEFT.x} ${LEFT.y}`);
    await waitTics(c, 35);
    const at = await c.rpc("player.camera", {});
    await exec(c, `save "${save}"`);
    await waitTics(c, 10);
    return at;
  });
  // [Doruk-Aksoy] With no level loaded before it, since a level already loaded gives the early respawn somewhere to stand.
  const loaded = await run({ loadgame: save }, async (c) => {
    await waitInLevel(c, scaled(30000));
    await waitTics(c, 10);
    return c.rpc("player.camera", {});
  }).catch((e) => { console.log(`loadforcedclass: ${e.message}`); return null; });
  const faults = judgeLoaded(loaded, saved);
  return { lines: [faults.length ? `FAIL MAP01: ${faults.join("; ")}` : "PASS MAP01: the saved player is back where they stood"], failed: faults.length ? 1 : 0 };
}
compareForcedClass.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "loadforcedclass" }), compareForcedClass);
