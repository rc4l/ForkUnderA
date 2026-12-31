// [Kaori-Chani] A client looking ahead through an actor's states says nothing of a jump that never
// runs: exit 0 when, at level 3, a monster whose untaken branch names a state it lacks prints "Jump
// target not found" on no client, and an actor that does run such a jump still prints it.
//
// usage:  node scenarios/netquietjump.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const MUTE = "ZxMuteJump", ASKS = "ZxAsksJump", LACKS = "ZxNoSuchState";
export const MUTES = 6, MUTE_ED = 9101, ASKS_ED = 9102;
// [Kaori-Chani] The tics the monsters chase while the logs are read.
export const CHASE = 350;

// [Kaori-Chani] The monster never holds the item, so only a look ahead goes into Looping: one made
// for the jump back to See, whose draw no client is told.
export const DECORATE = `
Actor ZxQuietItem : Inventory { }
Actor ${MUTE} ${MUTE_ED}
{
  Monster
  +NOPAIN
  +LOOKALLAROUND
  Health 9999
  Radius 16
  Height 56
  Speed 4
  States
  {
  Spawn:
    POSS A 5 A_Look
    Loop
  See:
    POSS A 0 A_JumpIfInventory("ZxQuietItem", 1, "Looping")
    POSS AABB 3 A_Chase("", "")
    POSS C 0 A_JumpIf(random(0, 2) == 0, "See")
    POSS CCDD 3 A_Chase("", "")
    Loop
  Looping:
    POSS A 0 A_Jump(256, "${LACKS}")
    POSS A 35
    Wait
  }
}
Actor ${ASKS} ${ASKS_ED}
{
  +NOINTERACTION
  States
  {
  Spawn:
    POSS A 10
    POSS A 0 A_Jump(256, "${LACKS}")
    Loop
  }
}
`;

export function buildQuietPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 1024, y: 256, angle: 90, type: 1 });
  addPlayerStarts(m, [[1152, 256], [896, 256], [1280, 256]]);
  for (let k = 0; k < MUTES; ++k) {
    m.thing({ x: 304 + (k * 288), y: 1792, angle: 270, type: MUTE_ED });
  }
  m.thing({ x: 1024, y: 1024, angle: 270, type: ASKS_ED });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] How often a log says each class lacks the state.
export function askedIn(log) {
  const said = {};
  for (const [, cls] of String(log).matchAll(/Jump target '[^']*' not found in (\w+)/g)) {
    said[cls] = (said[cls] ?? 0) + 1;
  }
  return said;
}

// [Kaori-Chani] A client runs the other actor's jump as its server does, so that message stays.
export function quietFaults(server, clients) {
  const faults = clients.filter(({ said }) => said[MUTE])
    .map(({ name, said }) => `${name} said ${said[MUTE]} times ${MUTE} lacks a state no jump took`);
  if (server[MUTE]) faults.push(`the server took ${MUTE}'s jump, so the run tested nothing`);
  if (!server[ASKS]) faults.push(`the server didn't say that ${ASKS}'s jump has no state`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const from = [set.server, ...set.clients].map((m) => readEngineLog(m.inst).length);
  await cap.waitTics(set.server.c, CHASE);
  const [server, ...rest] = [set.server, ...set.clients]
    .map((m, k) => askedIn(readEngineLog(m.inst).slice(from[k])));
  const faults = quietFaults(server, set.clients.map((m, k) => ({ name: who(m), said: rest[k] })));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: no client spoke of a jump not taken; the server of `
      + `${server[ASKS]} taken`, failed: 0 };
}

export const CONFIGS = [{ name: "snap3", players: 1, observers: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netquietjump", wad: buildQuietPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
