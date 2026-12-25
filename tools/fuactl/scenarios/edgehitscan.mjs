// [Doruk-Aksoy] Pistol shots near the far edge of a map 32,640 units wide, which end more than 32,768 units from the blockmap's origin: exit 0 when a shot at every yaw leaves a puff, as on NT2F MAP33 a trace whose end was cut to 32 bits looked in no block and hit nothing.
//
// usage:  node scenarios/edgehitscan.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The map's west and east walls, and the shooter's place, whose shots east and north-east run past the 32-bit span.
export const WEST = -16320, EAST = 16320, SHOOTER = { x: 15900, y: 200, z: 0, pitch: 0 };
// [Doruk-Aksoy] East, off the axes both ways, and west, where the end stays inside the span and the old trace worked.
export const YAWS = [0, 20, 45, 70, 110, 160, 200, 250, 290, 340];

export function buildEdgeHitscanWad() {
  const m = new UdmfMap();
  m.room(WEST, 0, EAST, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: SHOOTER.x, y: SHOOTER.y, angle: 0, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export function judgePuffs(label, puffs) {
  const missed = YAWS.filter((yaw) => !(puffs[yaw] > 0));
  return missed.length ? { line: `FAIL ${label}: no puff from the shots at yaw ${missed.join(", ")}`, failed: 1 }
    : { line: `PASS ${label}: a puff from each of ${YAWS.length} shots`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const count = async () => (await c.rpc("world.actors", { limit: 1000, all: true })).actors.filter((a) => /puff/i.test(a.c)).length;
  const puffs = {};
  for (const yaw of YAWS) {
    await c.rpc("player.setpos", { ...SHOOTER, angle: yaw });
    // [Doruk-Aksoy] The last shot's puff gone and the pistol ready again.
    for (let i = 0; i < 40 && await count(); i++) await cap.waitTics(c, 3);
    await cap.waitTics(c, 20);
    puffs[yaw] = 0;
    await cap.exec(c, "+attack", { quietMs: 30 });
    for (let i = 0; i < 8 && !puffs[yaw]; i++) { await cap.waitTics(c, 2); puffs[yaw] = await count(); }
    await cap.exec(c, "-attack", { quietMs: 30 });
  }
  return judgePuffs(label, puffs);
}

runScenarioIfMain(import.meta.url, () => ({ name: "edgehitscan", wad: buildEdgeHitscanWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
