// [Doruk-Aksoy] A save made on a map with no MAPINFO entry (its level info the default one, its snapshot the DSNP chunk) and one made on MAP01, each loaded in the session that saved it and in a fresh launch. Exit 0 when every load comes back in the level with the player where the save was made and the monster killed before it still dead.
//
// usage:  node scenarios/savenomapinfo.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { waitForFile } from "../src/fixtures.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] A map name no MAPINFO, Freedoom's included, defines.
export const NO_MAPINFO_MAP = "ZXNOINFO";

// [Doruk-Aksoy] Where the player stands when saving, away from the start at (64, 64).
export const SAVE_SPOT = { x: 320, y: 192, z: 0, angle: 0 };

// [Doruk-Aksoy] How near a loaded player must stand to where the save was made.
export const STOOD_WITHIN = 2;

// [Doruk-Aksoy] One room with the player start and a zombieman facing away at its far end.
export function buildMapWad(name) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  m.thing({ x: 896, y: 256, angle: 0, type: 3004, ambush: true });
  return wad(mapLumps(name, m));
}

// [Doruk-Aksoy] What is wrong with a load: no level, the player elsewhere than the save's spot, or the zombieman alive again.
export function judgeLoad(label, r) {
  if (!r.alive || !r.at) return [`${label}: the engine never came back in a level after the load${r.text ? ` (printed ${JSON.stringify(r.text.trim().slice(0, 160))})` : ""}`];
  const faults = [];
  const apart = Math.hypot(r.at.x - SAVE_SPOT.x, r.at.y - SAVE_SPOT.y);
  if (!(apart <= STOOD_WITHIN)) faults.push(`${label}: the player stands ${apart.toFixed(1)} units from where the save was made`);
  if (r.zombieHealth === null) faults.push(`${label}: the zombieman is gone`);
  else if (r.zombieHealth > 0) faults.push(`${label}: the zombieman killed before the save is alive again`);
  return faults;
}

// [Doruk-Aksoy] A hub of MAP01 (the zombieman's room) and MAP02, so a save made on MAP02 holds MAP01 in a SNAP chunk.
const HUB_MAPINFO = `cluster 1 { hub }
map MAP01 "Hub A" { cluster = 1 }
map MAP02 "Hub B" { cluster = 1 }
`;

export function buildHubPk3() {
  const b = new UdmfMap();
  b.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "BRICK1" } }));
  b.thing({ x: 64, y: 64, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: buildMapWad("MAP01") },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", b)) },
    { name: "mapinfo.txt", data: HUB_MAPINFO },
  ]);
}

// [Doruk-Aksoy] What is wrong after a hub save on MAP02 was loaded and MAP01 entered again: no level, or the zombieman killed there alive again.
export function judgeHubReturn(label, r) {
  if (!r.alive || !r.inLevel) return [`${label}: the engine never came back in a level${r.text ? ` (printed ${JSON.stringify(r.text.trim().slice(0, 160))})` : ""}`];
  if (r.zombieHealth === null) return [`${label}: MAP01's zombieman is gone`];
  return r.zombieHealth > 0 ? [`${label}: MAP01's zombieman, killed before leaving it, is alive again`] : [];
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 400 });

// [Doruk-Aksoy] The zombieman's health, or null when the level holds none.
async function zombieHealth(c) {
  const rows = (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];
  const z = rows.find((r) => r.c === "Zombieman");
  return z ? z.health : null;
}

// [Doruk-Aksoy] Loads the save and reads back the level, the player's spot and the zombieman.
async function loadAndRead(c, file) {
  const heard = cap.listen(c);
  await exec(c, `load "${file}"`).catch(() => "");
  await cap.sleep(1000);
  const tic = await c.rpc("sim.tic").catch(() => null);
  const inLevel = !!tic?.inlevel;
  const at = inLevel ? await c.rpc("player.camera", {}).catch(() => null) : null;
  const health = inLevel ? await zombieHealth(c).catch(() => null) : null;
  heard.off();
  return { alive: !!tic, at, zombieHealth: health, text: heard.text() };
}

// [Doruk-Aksoy] The hub check: kill MAP01's zombieman, go to MAP02 and save there, then in a fresh launch load it and go back to MAP01.
async function hubReturn(dir, { port, engine, launch, stop, connect }) {
  const pk3Path = path.join(dir, "hub.pk3");
  fs.writeFileSync(pk3Path, buildHubPk3());
  const save = path.join(dir, "hub.zds").replace(/\\/g, "/");
  const go = async (c, map) => { await cap.exec(c, `changemap ${map}`, cap.SLOW_COMMAND); await cap.waitInLevel(c); await cap.waitTics(c, 35); };
  const run = async (body) => {
    const inst = await launch({ engine, port, iwad: FREEDOOM2, map: "MAP01", extraArgs: ["-file", pk3Path], cvars: { ...MUTE, fua_render_in_background: 1 } });
    let c = null;
    try { c = await connect(inst); await cap.waitInLevel(c); return await body(c); } finally { if (c) c.close(); await stop(inst); }
  };
  await run(async (c) => {
    await cap.waitTics(c, 10);
    await exec(c, "kill monsters");
    await go(c, "MAP02");
    await exec(c, `save "${save}"`);
    await waitForFile(save, 30000);
  });
  return run(async (c) => {
    await cap.waitTics(c, 10);
    const heard = cap.listen(c);
    await exec(c, `load "${save}"`).catch(() => "");
    await cap.sleep(1000);
    const tic = await c.rpc("sim.tic").catch(() => null);
    let health = null;
    if (tic?.inlevel) { await go(c, "MAP01"); health = await zombieHealth(c).catch(() => null); }
    heard.off();
    return judgeHubReturn("a hub save made on MAP02, loaded, then MAP01 entered", { alive: !!tic, inLevel: !!tic?.inlevel, zombieHealth: health, text: heard.text() });
  });
}

// [Doruk-Aksoy] Every check: for each map, kill the zombieman, stand at the spot, save, step away and load in the same session, then load in a fresh launch.
export async function compareSaveNoMapInfo({ port = 7797, engine } = {}, deps = {}) {
  const { launch = launchInstance, stop = stopInstance, connect = attach } = deps;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fua-savenomapinfo-"));
  const faults = [];
  for (const map of [NO_MAPINFO_MAP, "MAP01"]) {
    const wadPath = path.join(dir, `${map}.wad`);
    fs.writeFileSync(wadPath, buildMapWad(map));
    const save = path.join(dir, `${map}.zds`).replace(/\\/g, "/");
    const run = async (body) => {
      const inst = await launch({ engine, port, iwad: FREEDOOM2, map, extraArgs: ["-file", wadPath], cvars: { ...MUTE, fua_render_in_background: 1 } });
      let c = null;
      try { c = await connect(inst); await cap.waitInLevel(c); return await body(c); } finally { if (c) c.close(); await stop(inst); }
    };
    await run(async (c) => {
      await cap.waitTics(c, 10);
      await exec(c, "kill monsters");
      await c.rpc("player.setpos", { ...SAVE_SPOT });
      await cap.waitTics(c, 35);
      await exec(c, `save "${save}"`);
      await waitForFile(save, 30000);
      await c.rpc("player.setpos", { x: 128, y: 384, z: 0, angle: 0 });
      await cap.waitTics(c, 5);
      faults.push(...judgeLoad(`${map} loaded in the session that saved it`, await loadAndRead(c, save)));
    });
    await run(async (c) => {
      await cap.waitTics(c, 10);
      faults.push(...judgeLoad(`${map} loaded in a fresh launch`, await loadAndRead(c, save)));
    });
  }
  faults.push(...await hubReturn(dir, { port, engine, launch, stop, connect }));
  return { lines: [faults.length ? `FAIL ${NO_MAPINFO_MAP}: ${faults.join("; ")}` : `PASS ${NO_MAPINFO_MAP}: a save on a map without a MAPINFO entry and one on MAP01 each load in the session that saved them and in a fresh launch, the player where the save was made and the killed zombieman dead, and a hub save keeps the map left behind`], failed: faults.length ? 1 : 0 };
}
compareSaveNoMapInfo.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "savenomapinfo" }), compareSaveNoMapInfo);
