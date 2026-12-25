// [Doruk-Aksoy] What the render copy keeps from fill to fill, each subsector's light list, each sector's sky box and the seen bits, stays the live game's: exit 0 when no fill misses a change while lit missiles come and go, a sky viewpoint is removed mid-level and a save is loaded over a restarted map.
//
// usage:  node scenarios/copykept.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE, FILL_CHECK } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { execSlow } from "../src/telemetry.mjs";
import { parsePrescanReport } from "../src/copycheck.mjs";
import { counterStat } from "./xfloorfollow.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 160 };
const SAVE = "fuactl_copykept.zds";
export const BOX_TID = 21, EMITTER_ED = 15130;
// [Doruk-Aksoy] An emitter whose lit missiles each fly some rooms' worth of subsectors and die, so lights are made, relinked and destroyed on most tics.
export const DECORATE = `actor ZxLitEmitter ${EMITTER_ED}
{
  +NOINTERACTION
  +NOGRAVITY
  states
  {
  Spawn:
    TNT1 A 0
    TNT1 A 3 A_SpawnItemEx("ZxLitSpark", 0, 0, 32, 12, 0, 0, random(0, 359), SXF_NOCHECKPOSITION)
    loop
  }
}
actor ZxLitSpark
{
  +NOINTERACTION
  +NOGRAVITY
  states
  {
  Spawn:
    BAL1 A 20
    stop
  }
}
`;
export const GLDEFS = "pointlight ZXSPARKLIGHT\n{\n  color 1.0 0.4 0.2\n  size 96\n}\n\nobject ZxLitSpark\n{\n  frame BAL1 { light ZXSPARKLIGHT }\n}\n";

// [Doruk-Aksoy] A pillared hall under the default sky box with two emitters, a room that shows a sky box of its own by a SkyPicker, and both sky box rooms; script 1 removes the room's viewpoint.
export function buildCopyKeptPk3() {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 1536, 1536, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let x = 256; x < 1536; x += 320) for (let y = 256; y < 1536; y += 320)
    m.block(x, y, x + 64, y + 64, { ...ROOM, heightfloor: 48 }, hall, () => ({ texturebottom: "BRICK1" }));
  const own = m.room(4096, 0, 4608, 512, ROOM, () => ({ side: { texturemiddle: "BRICK1" } }));
  m.thing({ x: 4352, y: 384, angle: 0, type: THING.SkyPicker, arg0: BOX_TID });
  m.skyboxRoom(8192, 0);
  m.room(12288, 0, 12800, 512, { ...ROOM, textureceiling: "CEIL5_1" }, () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 12544, y: 256, height: 128, angle: 0, type: THING.SkyViewpoint, id: BOX_TID });
  m.thing({ x: 64, y: 64, angle: 45, type: 1 });
  m.thing({ x: 480, y: 480, angle: 0, type: EMITTER_ED });
  m.thing({ x: 1120, y: 1120, angle: 90, type: EMITTER_ED });
  const behavior = acsScripts([{ code: [...callSpecial(SPECIAL.Thing_Remove, [BOX_TID]), PCD.TERMINATE], open: false, number: 1 }], []);
  return { own, data: pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }, { name: "gldefs.txt", data: GLDEFS }]) };
}

const MAP = buildCopyKeptPk3();

// [Doruk-Aksoy] What is wrong with the run: a stage whose fills missed something or were not checked, no light list read again, or a sky box that did not go and come back.
export function copyKeptFaults({ stages, changed, boxes }) {
  const faults = stages.filter((s) => !s.fills.found || s.fills.walked === 0).map((s) => `${s.name}: no fill was checked`);
  for (const s of stages) if (s.fills.differed > 0) faults.push(`${s.name}: ${s.fills.differed} fills' worth missed, the first ${s.fills.first}`);
  if (changed === null) faults.push("fua_stats printed no copy/light_lists_changed");
  else if (!(changed > 0)) faults.push("no light joined or left a subsector, so the lists were never tested");
  const want = [true, false, true];
  boxes.forEach((b, i) => { if (b !== want[i]) faults.push(`the room ${b ? "had" : "had not"} its own sky box ${["at the start", "after its viewpoint went", "after the load"][i]}`); });
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  const stages = [], boxes = [];
  const stage = async (name) => { stages.push({ name, fills: parsePrescanReport(await execSlow(c, "fua_copy_prescan_report")) }); };
  const box = async () => boxes.push((await c.rpc("world.skybox", { sector: MAP.own }))?.sector?.ceiling?.tid === BOX_TID);
  const go = async (x, y, angle) => { await c.rpc("player.setpos", { x, y, z: 0, angle, pitch: -20 }); await cap.waitTics(c, 35); };
  await cap.waitTics(c, 35);
  await box();
  const changed = counterStat(await execSlow(c, "fua_stats json copy/light_lists"), "copy/light_lists_changed", "mean");
  await stage("lights coming and going");
  // [Doruk-Aksoy] Both rooms looked at, so the save holds seen bits the restarted map has not.
  await go(4224, 256, 0);
  await cap.exec(c, `save ${SAVE}`, { quietMs: 400 });
  await cap.waitTics(c, 10);
  await cap.exec(c, "puke 1");
  await cap.waitTics(c, 35);
  await box();
  await stage("the viewpoint removed");
  await cap.exec(c, "map MAP01", cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 35);
  await cap.exec(c, `load ${SAVE}`, { quietMs: 400 });
  await cap.waitInLevel(c);
  await cap.waitTics(c, 35);
  await box();
  await stage("a save loaded over a restart");
  const faults = copyKeptFaults({ stages, changed, boxes });
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${stages.map((s) => s.fills.walked).join(", ")} fills missed nothing, ${changed.toFixed(1)} light lists read again a frame`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, ...FILL_CHECK } }];

runScenarioIfMain(import.meta.url, () => ({ name: "copykept", wad: MAP.data, maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
