// [Doruk-Aksoy] A map reset keeps a UDMF thing's health as the map set it: doublehealth stays doubled once, a factor's start health is kept, and a thing placed dead
// (health 0) dies again a tic after the reset as at the map's start, its death special running each time; exit 0 when every check holds.
//
// usage:  node scenarios/udmfreset.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, checksScript, failedChecks, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const STATUE = "ZXUdmfResetStatue", STATUE_ED = 15096, STATUE_HEALTH = 20;
export const COUNTER_CVAR = "zx_udmfreset_wrong";
export const DEATH_CVAR = "zx_udmfreset_deaths";
export const DEATH_SCRIPT = 4;
// [Doruk-Aksoy] GetActorProperty's numbers (APROP_) and ClassifyActor's living and dead bits (p_acs.cpp).
export const APROP = { health: 0, spawnHealth: 17 };
export const ACTOR_ALIVE = 0x20, ACTOR_DEAD = 0x40;

// [Doruk-Aksoy] Each statue: its tid, its map keys, and what script 1 does to it before the reset (nothing, kill it, or hurt it).
export const STATUES = [
  { tid: 31, name: "untouched doubled", keys: { doublehealth: true }, before: "none" },
  { tid: 32, name: "killed doubled", keys: { doublehealth: true }, before: "kill" },
  { tid: 33, name: "hurt doubled", keys: { doublehealth: true }, before: "hurt" },
  { tid: 34, name: "placed dead", keys: { health: 0, special: SPECIAL.ACS_Execute, arg0: DEATH_SCRIPT }, before: "none" },
  { tid: 35, name: "killed half-health", keys: { health: 0.5 }, before: "kill" },
];
const byTid = (tid) => STATUES.find((s) => s.tid === tid);

// [Doruk-Aksoy] What script 2 reads after the reset, as [what, kind, arg, want].
export const CHECKS = [
  ...[31, 32, 33].map((tid) => [`the ${byTid(tid).name} statue's health`, "prop", [tid, APROP.health], 2 * STATUE_HEALTH]),
  ["the placed dead statue is dead", "life", 34, ACTOR_DEAD],
  ["the killed half-health statue's health", "prop", [35, APROP.health], STATUE_HEALTH / 2],
  ["the killed half-health statue's start health", "prop", [35, APROP.spawnHealth], STATUE_HEALTH / 2],
];

// [Doruk-Aksoy] The words that leave a statue's value on the stack: an actor property, or whether it lives or is dead.
export const READ = {
  prop: ([tid, prop]) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, prop, PCD.GETACTORPROPERTY],
  life: (tid) => [PCD.PUSHNUMBER, tid, PCD.CLASSIFYACTOR, PCD.PUSHNUMBER, ACTOR_ALIVE | ACTOR_DEAD, PCD.ANDBITWISE],
};

// [Doruk-Aksoy] A zombieman that never leaves its spawn state.
export const DECORATE = `actor ${STATUE} : ZombieMan ${STATUE_ED}\n{\n  Health ${STATUE_HEALTH}\n  DropItem ""\n  states\n  {\n  Spawn:\n    POSS A -1\n    stop\n  }\n}\n`;

export function buildUdmfResetMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 64, angle: 90, type: 1 });
  STATUES.forEach((s, i) => m.thing({ x: 128 + i * 192, y: 384, angle: 270, type: STATUE_ED, id: s.tid, ...s.keys }));
  return m;
}

// [Doruk-Aksoy] Script 1, before the reset: each statue is killed or hurt as STATUES says.
function changeStatues() {
  const act = (s) => (s.before === "kill" ? callSpecial(SPECIAL.Thing_Destroy, [s.tid])
    : s.before === "hurt" ? [PCD.PUSHNUMBER, s.tid, PCD.PUSHNUMBER, APROP.health, PCD.PUSHNUMBER, 5, PCD.SETACTORPROPERTY] : []);
  return [...STATUES.flatMap(act), PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 4, the placed dead statue's death special: adds one to DEATH_CVAR.
const deathScript = [PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, PCD.GETCVAR, PCD.PUSHNUMBER, 1, PCD.ADD, PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] Script 2 comes first: checksScript resolves its jumps from the lump's first word.
export function udmfResetBehavior() {
  return acsScripts([
    { code: checksScript(CHECKS, READ), open: false, number: 2 },
    { code: changeStatues(), open: false, number: 1 },
    { code: deathScript, open: false, number: DEATH_SCRIPT },
  ], [COUNTER_CVAR, DEATH_CVAR]);
}

// [Doruk-Aksoy] The map given (netudmfreset's adds player starts), its scripts, the statue and the counters.
export function buildUdmfResetPk3(map = buildUdmfResetMap()) {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", map, { behavior: udmfResetBehavior() })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\nserver int ${DEATH_CVAR} = 0;\n` },
  ]);
}

const cvarValue = (text, name) => {
  const m = new RegExp(`"${name}" is "(-?\\d+)"`).exec(String(text));
  return m ? Number(m[1]) : null;
};

// [Doruk-Aksoy] The failures: the check script's bits, and the placed dead statue's death special, which runs at the map's start and again after the reset.
export function judgeCounters(wrong, deaths) {
  const faults = [];
  if (wrong === null || wrong < 1) faults.push("the check script never ran");
  else faults.push(...failedChecks(CHECKS, wrong));
  if (deaths !== 2) faults.push(`the placed dead statue's death special ran ${deaths ?? "no"} times, not twice`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, "puke 1");
  await cap.waitTics(c, 10);
  await cap.exec(c, "resetmap");
  await cap.waitTics(c, 15);
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 15);
  const faults = judgeCounters(cvarValue(await cap.exec(c, COUNTER_CVAR, { quietMs: 400 }), COUNTER_CVAR),
    cvarValue(await cap.exec(c, DEATH_CVAR, { quietMs: 400 }), DEATH_CVAR));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: every statue came back with the health the map gave it, and the placed dead one died again`, failed: 0 };
}

// [Doruk-Aksoy] Survival, a mode whose maps reset, with monsters, which launches leave out, set before the map loads.
export const SIDES = [{ name: "vk", launchCvars: { survival: 1, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "udmfreset", wad: buildUdmfResetPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
