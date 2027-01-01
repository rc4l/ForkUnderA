// [MGOOOOOO] A map reset, which every survival round starts with, keeps MBF21's kill-monsters sectors deadly: a monster on one dies at the map's start and again after the reset, while one on a plain floor lives; exit 0 when both hold.
//
// usage:  node scenarios/resetkillfloor.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const STATUE = "ZXKillFloorStatue", STATUE_ED = 15097;
// [MGOOOOOO] MBF21's sector bit 13 as a Doom map stores it, which xlat/doom.txt turns into the engine's 0x10000.
export const KILL_MONSTERS = 0x2000;
// [MGOOOOOO] Where each statue stands and whether its floor kills monsters.
export const STATUES = [{ x: 192, deadly: true }, { x: 576, deadly: false }];

// [MGOOOOOO] A monster that never moves, so it stays on the floor it was put on.
export const DECORATE = `actor ${STATUE} : ZombieMan ${STATUE_ED}\n{\n  DropItem ""\n  states\n  {\n  Spawn:\n    POSS A -1\n    stop\n  }\n}\n`;

// [MGOOOOOO] The namespace whose sector specials are a Doom map's numbers.
export function buildKillFloorMap() {
  const m = new UdmfMap({ namespace: "zdoomtranslated" });
  const room = m.room(0, 0, 768, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const edge = () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" });
  STATUES.forEach((s) => {
    m.block(s.x - 64, 320, s.x + 64, 448, { ...ROOM, special: s.deadly ? KILL_MONSTERS : 0 }, room, edge, edge);
    m.thing({ x: s.x, y: 384, angle: 270, type: STATUE_ED });
  });
  m.thing({ x: 384, y: 64, angle: 90, type: 1 });
  return m;
}

export function buildKillFloorPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildKillFloorMap())) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [MGOOOOOO] What is wrong with who lives: the statue on the deadly floor must be dead and the other alive.
export function judgeStatues(actors, when) {
  return STATUES.flatMap((s) => {
    const lives = (actors || []).some((a) => a.c === STATUE && a.health > 0 && Math.abs(a.x - s.x) < 32);
    if (s.deadly && lives) return [`${when}, the monster on the kill-monsters floor lives`];
    return !s.deadly && !lives ? [`${when}, the monster on the plain floor is dead`] : [];
  });
}

export async function judgeLaunch(c, inst, label) {
  const actors = async () => (await c.rpc("world.actors", { all: true }))?.actors;
  await cap.waitTics(c, 20);
  const faults = judgeStatues(await actors(), "at the map's start");
  await cap.exec(c, "resetmap");
  await cap.waitTics(c, 20);
  faults.push(...judgeStatues(await actors(), "after the reset"));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the kill-monsters floor kills before and after the reset`, failed: 0 };
}

// [MGOOOOOO] Survival, a mode whose maps reset, with monsters, which launches leave out, set before the map loads.
export const SIDES = [{ name: "vk", launchCvars: { survival: 1, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "resetkillfloor", wad: buildKillFloorPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
