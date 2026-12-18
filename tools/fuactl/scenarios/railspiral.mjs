// [Doruk-Aksoy] A rail's spiral lives its duration (uzdoom@a8e7a7c9c9 p_effect.cpp:802): exit 0 when a default (0) duration rail's spiral is still there 20 tics after it
// fired, as 3.3's and UZDoom's are, where a 10-tic one is gone.
//
// usage:  node scenarios/railspiral.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const RGF_SILENT = 1, RGF_EXPLICITANGLE = 4;
export const TURRET_TID = 7;
// [Doruk-Aksoy] Each turret's rail duration, the fade step its spiral spawns with, and whether it is still there LATER tics after it fired.
export const TURRETS = [
  { name: "ZxSpiralDefault", ednum: 20530, x: 160, color: "FF 00 00", duration: 0, fadestep: 1 / 35, later: true },
  { name: "ZxSpiralTen", ednum: 20531, x: 352, color: "00 00 FF", duration: 10, fadestep: 1 / 10, later: false },
];
export const LATER = 20;

// [Doruk-Aksoy] A turret fires one spiral-only rail north when Thing_Activate wakes it.
const turret = (t) => `actor ${t.name} : SwitchableDecoration ${t.ednum}\n{\n\tRadius 8\n\tHeight 16\n\tStates\n\t{\n\tSpawn:\n\tInactive:\n\t\tTNT1 A -1\n\t\tStop\n\tActive:\n`
  + `\t\tTNT1 A 0 A_CustomRailgun(0, 0, "${t.color}", "none", ${RGF_SILENT | RGF_EXPLICITANGLE}, 0, 0, "BulletPuff", 0, 0, 0, ${t.duration})\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`;
export const DECORATE = TURRETS.map(turret).join("");

export function buildRailSpiralPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 32, angle: 90, type: 1 });
  for (const t of TURRETS) m.thing({ x: t.x, y: 96, angle: 90, type: t.ednum, id: TURRET_TID });
  const scripts = [{ code: [...callSpecial(SPECIAL.Thing_Activate, [TURRET_TID]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts) })) }, { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] A turret's spiral particles among a machine's rows: size 3, fading by the turret's step.
export const spiralOf = (rows, t) => (rows || []).filter((r) => r.size === 3 && r.sizestep === 0 && Math.abs(r.fadestep - t.fadestep) < 1e-4);

// [Doruk-Aksoy] What is wrong with the rows read just after the rails fired (`early`) and LATER tics on.
export function judgeSpirals(early, later) {
  const faults = [];
  for (const t of TURRETS) {
    if (!spiralOf(early, t).length) faults.push(`${t.name}'s spiral (duration ${t.duration}) is gone by its first read`);
    const left = spiralOf(later, t).length;
    if (t.later && !left) faults.push(`${t.name}'s spiral (duration ${t.duration}) is gone ${LATER} tics after it fired`);
    if (!t.later && left) faults.push(`${left} of ${t.name}'s spiral particles (duration ${t.duration}) are still there ${LATER} tics after it fired`);
  }
  return faults;
}

const particles = (c) => c.rpc("world.particles", {}).catch(() => null);

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const start = (await particles(c))?.tic ?? 0;
  await c.rpc("console.exec", { text: "puke 1" });
  // [Doruk-Aksoy] The first read once the 10-tic rail's spiral shows, so both rails have fired and neither has had its time, given up on after 8 tics.
  let early;
  do early = await particles(c); while (early && !spiralOf(early.particles, TURRETS[1]).length && early.tic - start < 8);
  await cap.waitTics(c, LATER);
  const faults = judgeSpirals(early?.particles, (await particles(c))?.particles);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: a default rail's spiral is still there ${LATER} tics on, a 10-tic one's is gone`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "railspiral", wad: buildRailSpiralPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
