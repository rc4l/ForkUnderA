// [MGOOOOOO] What an actor changes and takes back within a few tics, told while snapshots overtake each other or while a client's answers to them are lost: a scale, a size it is only spawned with, a size
// taken back during an outage, a step sideways and one up a tic apart, and the actor index a lobbed missile is given in the air; exit 0 when the client ends up with the server's for every one of them and has the index where it was given.
//
// usage:  node scenarios/netreorder.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT, SCRIPTF, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { FN } from "./actorindex.mjs";

const ED = { twice: 14311, shrunk: 14312, outage: 14313, lob: 14314, stepped: 14315, risen: 14316 };
const TID = { twice: 51, shrunkSpots: 52, outage: 53, lob: 54, stepped: 55, risen: 56 };
const COUNT = 48, ROUNDS = 5;
// [MGOOOOOO] The index the lobbed missile is given, its speed, how far on a client may first find it, and the scripts that give it and look for it.
const INDEX = 77, LOB_SPEED = 10, LATE = 35, GIVE = 5, LOOK = 6;
const THING = (name, number, states) => `ACTOR ${name}${number ? ` ${number}` : ""}
{
  Radius 16
  Height 56
  +NOGRAVITY
  States
  {
  Spawn:
${states.map((l) => (/:$/.test(l) ? `  ${l}` : `    ${l}`)).join("\n")}
  }
}
`;
// [MGOOOOOO] One that goes somewhere on one tic and elsewhere on the next, [sideways, up] each, then stands, so no later record tells its place again.
export const STEP = 24, RISE = 8;
const flies = ([x, z]) => `A_ChangeVelocity(${x}, 0, ${z}, CVF_REPLACE)`;
const moving = (name, number, first, then) => THING(name, number, ["POSS A -1", "Stop", "Go:", "POSS A 1 A_SetTics(random(1, 60))", `POSS A 1 ${flies(first)}`, `POSS A 1 ${flies(then)}`, `POSS A -1 ${flies([0, 0])}`, "Stop"]).replace("+NOGRAVITY", "+NOINTERACTION");
export const DECORATE = THING("ZxTwice", ED.twice, ["POSS A -1", "Stop", "Go:", "POSS A 1 A_SetTics(random(1, 60))", "POSS A 1 A_SetScale(2.0)", "POSS A -1 A_SetScale(1.0)", "Stop"])
  + THING("ZxOutage", ED.outage, ["POSS A -1", "Stop", "Go:", "POSS A 1 A_SetTics(random(1, 30))", "POSS A 2 A_SetSize(8, 24)", "POSS A -1 A_SetSize(16, 56)", "Stop"])
  + THING("ZxShrunk", 0, ["POSS A 0", "POSS A 0 A_SetSize(8, 24)", "POSS A 1 A_SetTics(random(1, 6))", "POSS A 105 A_SetSize(16, 56)", "Stop"])
  + THING("ZxShrunkSpot", ED.shrunk, ["TNT1 A -1", "Stop", "Go:", "TNT1 A 1 A_SetTics(random(1, 60))", `TNT1 A -1 A_SpawnItemEx("ZxShrunk")`, "Stop"])
  + moving("ZxStepped", ED.stepped, [STEP, 0], [0, RISE]) + moving("ZxRisen", ED.risen, [0, RISE], [STEP, 0])
  + `ACTOR ZxLobbed
{
  Radius 6
  Height 8
  Speed ${LOB_SPEED}
  Projectile
  -NOGRAVITY
  Gravity 0.125
  States
  {
  Spawn:
    PLSS A 12
    PLSS A -1 ACS_ExecuteAlways(${GIVE}, 0, 0)
    Stop
  Death:
    TNT1 A 1
    Stop
  }
}
` + THING("ZxLobber", ED.lob, ["POSS A -1", "Stop", "Go:", "POSS A 5", `POSS A -1 A_CustomMissile("ZxLobbed", 32, 0, 0, CMF_AIMDIRECTION, 40)`, "Stop"]);

export function buildReorderPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1536, { heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 1024, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1088, 128]]);
  const row = (type, id, y) => { for (let i = 0; i < COUNT; i++) m.thing({ x: 128 + (i % 24) * 72, y: y + Math.floor(i / 24) * 72, angle: 90, type, id }); };
  row(ED.twice, TID.twice, 384);
  row(ED.outage, TID.outage, 640);
  row(ED.shrunk, TID.shrunkSpots, 896);
  row(ED.stepped, TID.stepped, 1088);
  row(ED.risen, TID.risen, 1352);
  m.thing({ x: 128, y: 1280, angle: 0, type: ED.lob, id: TID.lob });
  // [MGOOOOOO] Script N sends the things of the Nth kind to their Go, string 0.
  const go = (number, tid) => ({ code: [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE], type: SCRIPT.CLOSED, number });
  const says = (string, ref) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, string, PCD.PRINTSTRING, ...ref, PCD.GETACTORX, PCD.PUSHNUMBER, 65536, PCD.DIVIDE, PCD.PRINTNUMBER, PCD.ENDLOG];
  const byIndex = callFunc(FN.ActorByIndex, [INDEX]);
  const give = { number: GIVE, type: SCRIPT.CLOSED, code: [...callFunc(FN.SetActorIndex, [0, INDEX]), PCD.DROP, ...says(1, [PCD.PUSHNUMBER, 0]), PCD.TERMINATE] };
  // [MGOOOOOO] On the client: each tic while nothing holds the index, then once where its holder is, then each tic till it is gone.
  const look = { number: LOOK, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE, code: (at) => new AcsScript().label("none").emit(PCD.DELAYDIRECT, 1, ...byIndex).jump(PCD.IFNOTGOTO, "none")
    .emit(...says(2, byIndex)).label("held").emit(PCD.DELAYDIRECT, 1, ...byIndex).jump(PCD.IFGOTO, "held").jump(PCD.GOTO, "none").words(at) };
  return pk3([{ name: "DECORATE", data: DECORATE },
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([go(1, TID.twice), go(2, TID.shrunkSpots), go(3, TID.outage), go(4, TID.lob), give, look, go(7, TID.stepped), go(8, TID.risen)], ["Go", "GIVEN AT ", "FOUND AT "]) })) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [], eye = set.clients[0];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  const say = (text) => cap.exec(sc, text, { quietMs: 40 });
  // [MGOOOOOO] The body a client draws for each thing of a class, its mirror where one stands, by its net id.
  const drawn = async (c, cls) => {
    const rows = (await actorRows(c, { all: true, mirrors: true })).filter((r) => r.c === cls), by = new Map();
    for (const r of rows) if (r.mirror || !by.has(r.netid)) by.set(r.netid, r);
    return by;
  };
  const differ = async (cls, of) => {
    const s = await drawn(sc, cls), c = await drawn(eye.c, cls);
    let wrong = 0;
    for (const [id, r] of s) if (!c.has(id) || Math.abs(of(c.get(id)) - of(r)) > 0.01) ++wrong;
    return { wrong, of: s.size };
  };
  await cap.waitTics(sc, 35);

  await say("fua_snap_debug_holdbackgap 2");
  let wrong = 0, seen = 0;
  for (let k = 0; k < ROUNDS; k++) {
    await say("fua_snap_debug_holdback 30");
    await say("puke 1");
    await cap.waitTics(sc, 75);
    await say("fua_snap_debug_holdback 0");
    await cap.waitTics(sc, 20);
    const r = await differ("ZxTwice", (a) => a.sx);
    wrong += r.wrong; seen += r.of;
  }
  line(wrong === 0 && seen > 0, "a scale taken back a tic later, snapshots out of order", `${wrong} of ${seen} are drawn at another scale than the server's`);

  // [MGOOOOOO] A record that tells one part of a place, overtaken by the next, which tells the other.
  for (const [script, cls, what] of [[7, "ZxStepped", "a step sideways, then one up"], [8, "ZxRisen", "a step up, then one sideways"]]) {
    wrong = seen = 0;
    for (let k = 0; k < ROUNDS; k++) {
      await say("fua_snap_debug_holdback 30");
      await say(`puke ${script}`);
      await cap.waitTics(sc, 75);
      await say("fua_snap_debug_holdback 0");
      await cap.waitTics(sc, 20);
      const r = await differ(cls, (a) => a.x + a.z);
      wrong += r.wrong; seen += r.of;
    }
    line(wrong === 0 && seen > 0, `${what}, snapshots out of order`, `${wrong} of ${seen} are drawn off the server's place`);
  }

  wrong = seen = 0;
  for (let k = 0; k < ROUNDS; k++) {
    await say("fua_snap_debug_holdback 30");
    await say("puke 2");
    await cap.waitTics(sc, 66);
    await say("fua_snap_debug_holdback 0");
    await cap.waitTics(sc, 16);
    const r = await differ("ZxShrunk", (a) => a.rad);
    wrong += r.wrong; seen += r.of;
    await cap.waitTics(sc, 110);
  }
  line(wrong === 0 && seen > 0, "a size it only had for its first tics, snapshots out of order", `${wrong} of ${seen} are held at another size than the server's`);

  // [MGOOOOOO] The client's answers wait past the outage and come too old to count, as lost ones, while a fifth of the snapshots are lost.
  wrong = seen = 0;
  for (let k = 0; k < ROUNDS; k++) {
    await say("fua_snap_debug_ackdelay 200");
    await say("fua_snap_debug_loss 25");
    await say("puke 3");
    await cap.waitTics(sc, 42);
    await say("fua_snap_debug_loss 0");
    await say("fua_snap_debug_ackdelay 0");
    await cap.waitTics(sc, 40);
    const r = await differ("ZxOutage", (a) => a.rad);
    wrong += r.wrong; seen += r.of;
    await cap.waitTics(sc, 130);
  }
  line(wrong === 0 && seen > 0, "a size taken back while the client's answers were lost", `${wrong} of ${seen} are held at another size than the server's`);

  // [MGOOOOOO] The old netcode tells no client an actor's index (features/actor-refs).
  if (/legacy/.test(label)) return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
  for (let k = 0; k < ROUNDS; k++) {
    await say("puke 4");
    await cap.waitTics(sc, 110);
  }
  const at = (inst, word) => [...readEngineLog(inst).matchAll(new RegExp(`${word} AT (-?\\d+)`, "g"))].map((m) => Number(m[1]));
  const given = at(set.server.inst, "GIVEN"), found = at(eye.inst, "FOUND"), late = found.map((x, i) => x - given[i]);
  line(given.length === ROUNDS && found.length === ROUNDS && late.every((d) => Math.abs(d) <= LATE), "the index a lobbed missile is given in the air", `${who(eye)} found it ${late.map((d) => (d / LOB_SPEED).toFixed(0)).join(", ")} tics of flight after it was given, ${found.length} of ${given.length} times (at most ${(LATE / LOB_SPEED).toFixed(1)})`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const LAG = { players: 1, observers: 0, lag: "100" };
export const CONFIGS = [
  { name: "level2", ...LAG, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...LAG, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...LAG, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netreorder", wad: buildReorderPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
