// [Doruk-Aksoy] Generalized sector specials over a named one's number (features/sector-damage, ComputeNamedSpecial): exit 0 when binary maps' floors hurt by their bits alone,
// as in Boom and Zandronum, and UDMF's by the low byte, as in UZDoom. The build before read the low byte on every map, so Void Jumps' 0x84b floors ended its level on the first tic.
//
// usage:  node scenarios/binarysectors.mjs
import { UdmfMap, wad, mapLumps, hexenMapLumps, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] Each map's one room, its special in the format's own numbers and what a hurt every 32 tics takes; Doom's 0x100 is friction and 0x20 five damage, moved up by 3 bits.
export const CASES = {
  MAP01: { name: "Hexen format 0x84b, Void Jumps' floors", lumps: hexenMapLumps, special: 0x84b, hurt: 0 },
  MAP02: { name: "Hexen format 71, plain nukage", lumps: hexenMapLumps, special: 71, hurt: 5 },
  MAP03: { name: "Doom format 11 beside friction's bit", lumps: doomMapLumps, special: 0x100 | 11, hurt: 0 },
  MAP04: { name: "Doom format 11 beside 5 damage's bit", lumps: doomMapLumps, special: 0x20 | 11, hurt: 5 },
  MAP05: { name: "UDMF 0x847, nukage beside friction's bit, whose low byte UZDoom reads", lumps: mapLumps, special: 0x847, hurt: 5 },
};
// [Doruk-Aksoy] Three hurts, or four where the window catches one more.
export const RUN_TICS = 100;
export const HURTS = { min: 3, max: 4 };

export function buildMaps() {
  return pk3(Object.entries(CASES).map(([map, c]) => {
    const m = new UdmfMap();
    m.room(0, 0, 512, 512, { ...ROOM, special: c.special }, () => ({ side: { texturemiddle: "STARTAN2" } }));
    m.thing({ x: 256, y: 256, angle: 90, type: 1 });
    return { name: `maps/${map}.wad`, data: wad(c.lumps(map, m)) };
  }));
}

// [Doruk-Aksoy] What is wrong with a run from its start and end states, each { map, leveltime, health }.
export function judgeRun(c, before, after) {
  if (after.map !== before.map || after.leveltime < before.leveltime) return `the level ended (${before.map} to ${after.map}, level tic ${before.leveltime} to ${after.leveltime})`;
  const lost = before.health - after.health;
  const [least, most] = [c.hurt * HURTS.min, c.hurt * HURTS.max];
  return lost >= least && lost <= most ? null : `the floor took ${lost} health, not ${c.hurt ? `${least} to ${most}` : "0"}`;
}

async function stateOf(c) {
  const t = await c.rpc("sim.tic");
  const player = ((await c.rpc("world.actors", { limit: 100000 }))?.actors || []).find((a) => a.c === "DoomPlayer");
  return { map: t.map, leveltime: Number(t.leveltime), health: player?.health };
}

export async function judgeLaunch(c, inst, label, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, state = stateOf } = deps;
  const map = Object.keys(CASES).find((m) => label.includes(m));
  // [Doruk-Aksoy] The scenario sandbox turns god mode on, and a god takes no sector damage: off again, `god` being a toggle.
  if (/Mode ON/i.test(await exec(c, "god", { quietMs: 60 }))) await exec(c, "god", { quietMs: 60 });
  const before = await state(c);
  await waitTics(c, RUN_TICS);
  const fault = judgeRun(CASES[map], before, await state(c));
  return { line: `${fault ? "FAIL" : "PASS"} ${label}: ${CASES[map].name}${fault ? `: ${fault}` : ""}`, failed: fault ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "binarysectors", wad: buildMaps(), maps: Object.keys(CASES), sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
