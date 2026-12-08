// [Doruk-Aksoy] A save loaded while another loaded wad supplies its map: Freedoom's MAP01 saved, then loaded with a pwad replacing MAP01, and a pwad's MAP01 saved, then loaded with a second pwad replacing it. Exit 0 when each such load is refused and the engine plays on, and the same saves still load where their map's wad supplies it.
//
// usage:  node scenarios/savemapwad.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { waitForFile } from "../src/fixtures.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [Doruk-Aksoy] A map of rooms side by side (x, width) with the player start in the first, so each map has its own sector count.
export function buildRoomsWad(name, rooms) {
  const m = new UdmfMap();
  for (const [x, w] of rooms) m.room(x, 0, w, 512, ROOM, WALL);
  m.thing({ x: rooms[0][0] + 64, y: 64, angle: 90, type: 1 });
  return wad(mapLumps(name, m));
}

// [Doruk-Aksoy] What the engine prints when it refuses a save whose map another wad now supplies.
export const REFUSED = /holds (\S+) now/;

// [Doruk-Aksoy] How near a loaded player must stand to where the save was made.
export const STOOD_WITHIN = 2;

// [Doruk-Aksoy] What is wrong with a load that should have been refused: the engine stopped answering, or it printed no refusal.
export function judgeRefused(label, r) {
  if (!r.alive) return [`${label}: the engine stopped answering after the load`];
  return REFUSED.test(r.text) ? [] : [`${label}: the load was not refused (printed ${JSON.stringify(r.text.trim().slice(0, 200))})`];
}

// [Doruk-Aksoy] What is wrong with a load that should have worked: a refusal, no level, or the player standing elsewhere than the save's spot.
export function judgeLoaded(label, r, saved) {
  if (!r.alive || !r.at) return [`${label}: the engine never came back in a level after the load`];
  if (REFUSED.test(r.text)) return [`${label}: the load was refused`];
  const apart = Math.hypot(r.at.x - saved.x, r.at.y - saved.y);
  return apart <= STOOD_WITHIN ? [] : [`${label}: the player stands ${apart.toFixed(1)} units from where the save was made`];
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 400 });

// [Doruk-Aksoy] Every check: two saves, each loaded onto a set whose map another wad replaces and onto one where it does not.
export async function compareSaveMapWad({ port = 7796, engine } = {}, deps = {}) {
  const { launch = launchInstance, stop = stopInstance, connect = attach } = deps;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fua-savemapwad-"));
  const file = (name, bytes) => { const p = path.join(dir, name); fs.writeFileSync(p, bytes); return p; };
  const over = file("over.wad", buildRoomsWad("MAP01", [[0, 512], [1024, 256], [1536, 256]]));
  const other = file("other.wad", buildRoomsWad("MAP07", [[0, 512]]));
  const a = file("a.wad", buildRoomsWad("MAP01", [[0, 512]]));
  const b = file("b.wad", buildRoomsWad("MAP01", [[0, 256], [512, 256], [1024, 256], [1536, 256]]));
  const savePath = (name) => path.join(dir, name).replace(/\\/g, "/");
  const run = async (files, map, body) => {
    const inst = await launch({ engine, port, iwad: FREEDOOM2, map, extraArgs: files.length ? ["-file", ...files] : [], cvars: { ...MUTE, fua_render_in_background: 1 } });
    let c = null;
    try { c = await connect(inst); await cap.waitInLevel(c); return await body(c); } finally { if (c) c.close(); await stop(inst); }
  };
  const save = (files, map, name) => run(files, map, async (c) => {
    await cap.waitTics(c, 35);
    const at = await c.rpc("player.camera", {});
    await exec(c, `save "${savePath(name)}"`);
    await waitForFile(path.join(dir, name), 30000);
    return at;
  });
  const load = (files, map, name) => run(files, map, async (c) => {
    const heard = cap.listen(c);
    await exec(c, `load "${savePath(name)}"`).catch(() => "");
    await cap.sleep(1000);
    const tic = await c.rpc("sim.tic").catch(() => null);
    const at = tic?.inlevel ? await c.rpc("player.camera", {}).catch(() => null) : null;
    heard.off();
    return { alive: !!tic, at, text: heard.text() };
  });
  const faults = [];
  const iwadSave = await save([], "MAP01", "iwad.zds");
  faults.push(...judgeRefused("Freedoom's MAP01 loaded with a pwad's MAP01", await load([over], "MAP01", "iwad.zds")));
  faults.push(...judgeLoaded("Freedoom's MAP01 loaded with a pwad of another map", await load([other], "MAP07", "iwad.zds"), iwadSave));
  const pwadSave = await save([a], "MAP01", "pwad.zds");
  faults.push(...judgeRefused("a pwad's MAP01 loaded with a later pwad's MAP01", await load([a, b], "MAP01", "pwad.zds")));
  faults.push(...judgeLoaded("a pwad's MAP01 loaded with its pwad", await load([a, other], "MAP07", "pwad.zds"), pwadSave));
  return { lines: [faults.length ? `FAIL MAP01: ${faults.join("; ")}` : "PASS MAP01: a save whose map another wad now supplies is refused and play goes on, and each save loads where its map's wad supplies it"], failed: faults.length ? 1 : 0 };
}
compareSaveMapWad.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "savemapwad" }), compareSaveMapWad);
