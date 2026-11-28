// [Doruk-Aksoy] An attached light sits on its carrier at the end of every tic (features/dynlights): lights tick after their carriers, so a carrier gliding in one long state no longer leaves its light a tic behind.
//
// usage:  node scenarios/lightfollow.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 };
export const MOVER = "ZxLitMover", MOVER_ED = 15120, SPEED = 8;
// [Doruk-Aksoy] Started by its second state (a first state's action never runs), then one state that never changes, so only the light's own tic can move the light.
export const DECORATE = `actor ${MOVER} ${MOVER_ED}\n{\n  +NOINTERACTION\n  +NOGRAVITY\n  states\n  {\n  Spawn:\n    BAL1 A 1\n    BAL1 A 1 A_ChangeVelocity(${SPEED}, 0, 0, CVF_REPLACE)\n    BAL1 B -1\n    stop\n  }\n}\n`;
export const GLDEFS = `pointlight ZXMOVERLIGHT\n{\n  color 1.0 0.2 0.2\n  size 64\n}\n\nobject ${MOVER}\n{\n  frame BAL1 { light ZXMOVERLIGHT }\n}\n`;
// [Doruk-Aksoy] The tics sampled after the carrier settled into its long state, and how far a light may sit from it.
export const SAMPLES = 5, TOLERANCE = 0.01;

export function buildLightFollowPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  m.thing({ x: 256, y: 256, angle: 0, type: MOVER_ED, height: 32 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
  ]);
}

// [Doruk-Aksoy] How far the attached light sits from its carrier in one snapshot of the world, or a fault naming what is missing.
export function lightOffset(actors) {
  const mover = (actors || []).find((a) => a.c === MOVER);
  const light = (actors || []).find((a) => a.c === "DynamicLight");
  if (!mover) return { fault: "no carrier" };
  if (!light) return { fault: "no attached light" };
  return { offset: Math.hypot(light.x - mover.x, light.y - mover.y), moving: Math.hypot(mover.vx, mover.vy) > 0 };
}

// [Doruk-Aksoy] What is wrong across the samples: a missing actor, a carrier that stopped, or a light left behind it.
export function judgeOffsets(samples) {
  const faults = [];
  samples.forEach((s, i) => {
    if (s.fault) faults.push(`sample ${i}: ${s.fault}`);
    else if (!s.moving) faults.push(`sample ${i}: the carrier is not moving`);
    else if (s.offset > TOLERANCE) faults.push(`sample ${i}: the light sits ${s.offset.toFixed(2)} units from its carrier`);
  });
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const samples = [];
  for (let i = 0; i < SAMPLES; i++) {
    samples.push(lightOffset((await c.rpc("world.actors", { all: true }))?.actors));
    await cap.waitTics(c, 3);
  }
  const faults = judgeOffsets(samples);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the light sat on its gliding carrier at each of ${SAMPLES} tics`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "lightfollow", wad: buildLightFollowPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
