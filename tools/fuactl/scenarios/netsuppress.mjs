// [Kaori-Chani] A monster's death, a missile's bounce off a pillar, a toggled monster and a dormant
// one a late joiner takes in its full update, with the server's netcap counting the legacy commands
// for them: exit 0 when what the snapshot carries sends none of them, the death's exact move and
// the activations at level 3, the bounce sound from level 2, while legacy still sends each.
//
// usage:  node scenarios/netsuppress.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { parseCapture, commandNames, commandName, ENUMS } from "../src/netcap.mjs";
import { snapLevel } from "./netburrow.mjs";

export const STRINGS = ["ZxSupBouncer"];
export const DIE = 20430, TOGGLE = 20431, DORMANT = 20432, PILLAR = 20433;
export const DIE_TID = 21, TOGGLE_TID = 22, DORMANT_TID = 23, SPOT_TID = 30, BOUNCER_TID = 31;

export const DECORATE = `
Actor ZxSupDie ${DIE}
{
  Monster
  Radius 16
  Height 56
  Health 10
  States
  {
  Spawn:
    TROO A 10
    Loop
  Death:
    TROO I -1
    Stop
  }
}

Actor ZxSupToggle : ZxSupDie ${TOGGLE} {}

Actor ZxSupDormant : ZxSupDie ${DORMANT} {}

Actor ZxSupPillar ${PILLAR}
{
  +SOLID
  Radius 16
  Height 128
  States
  {
  Spawn:
    COLU A -1
    Stop
  }
}

Actor ZxSupBouncer
{
  Projectile
  Radius 8
  Height 8
  Damage 0
  +BOUNCEONWALLS
  +ALLOWBOUNCEONACTORS
  +BOUNCEONACTORS
  BounceFactor 1.0
  WallBounceFactor 1.0
  BounceCount 4
  BounceSound "misc/i_pkup"
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(10, 0, 0, CVF_REPLACE)
    Stop
  Death:
    BAL1 A 1
    Stop
  }
}
`;

const CLASSES = { die: "ZxSupDie", toggle: "ZxSupToggle", dormant: "ZxSupDormant" };

// [Kaori-Chani] Puked on the server: the toggle off and on, the death, then the bouncer fired east
// at the pillar 200 units away.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [
    ...callSpecial(SPECIAL.Thing_Deactivate, [TOGGLE_TID]),
    ...callSpecial(SPECIAL.Thing_Activate, [TOGGLE_TID]),
    ...callSpecial(SPECIAL.Thing_Destroy, [DIE_TID, 0]),
    ...callFunc(ACSF.SpawnSpotForced, [0, SPOT_TID, BOUNCER_TID, 0]), PCD.DROP,
    PCD.TERMINATE] },
];

export function buildSuppressMap() {
  const m = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 };
  m.room(0, 0, 1024, 512, room, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 64], [192, 64], [256, 64]]);
  m.thing({ x: 800, y: 448, angle: 180, type: DIE, id: DIE_TID });
  m.thing({ x: 800, y: 96, angle: 180, type: TOGGLE, id: TOGGLE_TID });
  m.thing({ x: 900, y: 96, angle: 180, type: DORMANT, id: DORMANT_TID, dormant: true });
  m.thing({ x: 600, y: 256, angle: 0, type: PILLAR });
  m.thing({ x: 400, y: 256, height: 32, angle: 0, type: THING.MapSpot, id: SPOT_TID });
  return m;
}

export function buildSuppressPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS, { enhanced: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSuppressMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The actor a captured command names: the short after its one id byte, or after
// both bytes of an extended command.
export function actorIdOf(line) {
  const at = (line.ext < 0 ? 1 : 2) * 2;
  const lo = parseInt(line.hex.slice(at, at + 2), 16);
  const hi = parseInt(line.hex.slice(at + 2, at + 4), 16);
  return Number.isNaN(lo) || Number.isNaN(hi) ? -1 : lo | (hi << 8);
}

// [Kaori-Chani] The legacy commands a capture holds for the fixture's actors: the death's exact
// move, any bounce sound, and the toggled and dormant monsters' activations.
export function sendsOf(lines, names, ids) {
  const sends = { death: 0, bounce: 0, activation: 0 };
  for (const l of lines) {
    const name = commandName(names, l.id, l.ext), id = actorIdOf(l);
    if (name === "SVC_MOVETHINGEXACT" && id === ids.die) sends.death++;
    else if (name === "SVC2_PLAYBOUNCESOUND") sends.bounce++;
    else if (/^SVC_THING(DE)?ACTIVATE$/.test(name) && (id === ids.toggle || id === ids.dormant))
      sends.activation++;
  }
  return sends;
}

const WHAT = { death: "exact moves at the death", bounce: "bounce sounds",
  activation: "activations" };

// [Kaori-Chani] From which level each send stops: the bounce sound where the bounce's own sound
// goes as a sound event, the others where the client holds only the mirror.
export const STOPS_AT = { death: 3, bounce: 2, activation: 3 };

// [Kaori-Chani] A fixture monster the server no longer lists, whose commands would go uncounted.
export function missingFaults(ids) {
  return Object.entries(ids).filter(([, id]) => id < 0)
    .map(([k]) => `the server lists no ${CLASSES[k]}`);
}

export function sendFaults(level, sends) {
  const faults = [];
  for (const [k, from] of Object.entries(STOPS_AT)) {
    const at = `at level ${level}`;
    if (level >= from && sends[k] > 0) faults.push(`${sends[k]} ${WHAT[k]} went out ${at}`);
    else if (level < from && sends[k] === 0) faults.push(`no ${WHAT[k]} went out ${at}`);
  }
  return faults;
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const level = snapLevel(config);
  const capFile = path.join(os.tmpdir(), `fua-netsuppress-${label.replace(/\W+/g, "-")}.netcap`)
    .replace(/\\/g, "/");
  fs.rmSync(capFile, { force: true });
  await cap.waitTics(sc, 35);
  await cap.exec(sc, `fua_netcap_start "${capFile}"`);
  await cap.exec(sc, "puke 1");
  await cap.waitTics(sc, 70);
  // [Kaori-Chani] The joiner's full update tells it of the dormant monster.
  await addClient(set, { role: "observer" });
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "fua_netcap_stop");
  const rows = (await sc.rpc("world.actors", { limit: 100000 }))?.actors || [];
  const ids = Object.fromEntries(Object.entries(CLASSES)
    .map(([k, c]) => [k, rows.find((a) => a.c === c)?.netid ?? -2]));
  const text = fs.existsSync(capFile) ? fs.readFileSync(capFile, "utf8") : "";
  const sends = sendsOf(parseCapture(text), commandNames(fs.readFileSync(ENUMS, "utf8")), ids);
  const counts = `level ${level} sent ${sends.death} exact moves at the death, `
    + `${sends.bounce} bounce sounds and ${sends.activation} activations`;
  const faults = [...missingFaults(ids), ...sendFaults(level, sends)];
  return result(label, faults.length ? [...faults, counts] : faults, counts);
}

// [Kaori-Chani] Legacy proves the fixture provokes every send, which levels 2 and 3 then stop.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsuppress", wad: buildSuppressPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
