// [Kaori-Chani] What a weapon's Ready entry writes, on a client that joins while the weapon is up:
// a joiner raises it itself, and a psprite record ends that raise early. Two guns take 11
// seconds to raise, so the record always comes mid-raise, one of them jumping in Ready's head, and
// a third is raised in a tic, so it always comes after. Exit 0 when each client watching a gun ran
// its Ready entry once, and then, at level 3, once more for each shot, refire and jump back to
// Ready the server's gun made.
//
// usage:  node scenarios/netweaponraise.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorDef } from "../src/decoratechecks.mjs";
import { withNetCopies, addPlayerStarts, runSteps, result, who } from "../src/netacs.mjs";
import { addClient, atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { fn } from "./acsactordata.mjs";
import { tapLine } from "./netfirescripts.mjs";

export const SLOW = "ZxSlowRaise", JUMP = "ZxJumpRaise", QUICK = "ZxQuickRaise", KEY = "ZxReadied";
export const GUNS = [SLOW, JUMP, QUICK];
// [Kaori-Chani] A raise is 16 runs of A_Raise: the slow gun's, one in 24 tics, outlasts any join's
// first records, and the quick one's are over in the tic that starts them.
export const RAISE_STEPS = 16, SLOW_TICS = 24;
export const RAISE_TICS = RAISE_STEPS * SLOW_TICS;
// [Kaori-Chani] The start weapon's lowering, 16 tics, with the link's delay.
export const SWITCH_TICS = 70, SETTLE_TICS = 70, HOLD_TICS = 40;
// [Kaori-Chani] Each way back to Ready: a shot's end, a refire's once let go, and a jump the
// server tells, each press one more run of Ready's entry.
export const LANES = [
  { name: "shot", button: "attack", presses: 3 },
  { name: "refire", button: "attack", presses: 1, held: true },
  { name: "jump", button: "altattack", presses: 3 },
];

// [Kaori-Chani] The jump comes 12 tics into a shot, past a tap, or the button fires again.
export const gun = (name, head, ...raise) => actorDef(`${name} : Weapon`, ["Weapon.AmmoUse 0"], [
  "TNT1 A -1", "Stop",
  "Ready:", `TNT1 A 0 fua_SetActorData(${KEY}, fua_GetActorData(${KEY}) + 1)`, ...head,
  "Idle:", "TNT1 A 1 A_WeaponReady", "Loop", "Up:", "TNT1 A 1 A_WeaponReady", "Loop",
  "Deselect:", "TNT1 A 1 A_Lower", "Loop", "Select:", ...raise, "Loop",
  "Fire:", "TNT1 A 4", "TNT1 A 4 A_ReFire", "Goto Ready",
  "AltFire:", "TNT1 A 12", 'TNT1 A 4 A_Jump(256, "Ready")', "TNT1 A 4", "Goto Ready"]);
// [Kaori-Chani] The gun jumps on holding itself, which every client watching it knows.
const slow = `TNT1 A ${SLOW_TICS} A_Raise`;
export const DECORATE = gun(SLOW, [], slow)
  + gun(JUMP, [`TNT1 A 0 A_JumpIfInventory("${JUMP}", 1, "Up")`], slow)
  + gun(QUICK, [], `TNT1 ${"A".repeat(RAISE_STEPS - 1)} 0 A_Raise`, "TNT1 A 1 A_Raise");

// [Kaori-Chani] Script 1 logs its activator's count on whichever machine runs it.
export const STRINGS = ["zxreadied ", KEY];
export const SCRIPTS = [{ number: 1, type: SCRIPT.CLOSED, code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0,
  PCD.PRINTSTRING, ...fn("GetActorData", fn("GetActorHandle", 0), 1, 0), PCD.PRINTNUMBER,
  PCD.ENDLOG, PCD.TERMINATE] }];
export const STARTS = [[576, 256], [448, 640], [576, 640], [704, 640]];

export function buildWeaponRaisePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 256, angle: 90, type: 1 });
  addPlayerStarts(m, STARTS);
  const behavior = acsScripts(withNetCopies(SCRIPTS, [1]), STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] The count a machine logged, or null.
export function countIn(text) {
  const m = /zxreadied (-?\d+)/.exec(String(text));
  return m ? Number(m[1]) : null;
}

// [Kaori-Chani] Who watches a gun: the late joiner, and the other holder's client, which saw it
// brought up. Its own holder's client predicts it, so it is reported and not judged.
export const watchers = (clients, i) => clients.filter((_, k) => k !== i);

// [Kaori-Chani] What is wrong with gun `i`'s raise, up before the join: the server ran Ready's
// entry once, or the fixture is invalid, and each watcher once too, `seen` its name and count.
export function raiseFaults(i, server, seen) {
  if (server !== 1)
    return [`the server ran ${GUNS[i]}'s Ready entry ${server} times, so the fixture is invalid`];
  return seen.filter(([, n]) => n !== 1)
    .map(([name, n]) => `${name} ran ${GUNS[i]}'s Ready entry ${n} times as it was raised, `
      + "not once");
}

// [Kaori-Chani] What is wrong with a lane, from the counts before and after it: the server's gun
// came back to Ready once a press, and each watcher's as often as the server's.
export function laneFaults(lane, i, server, seen) {
  const made = server[1] - server[0];
  if (made !== lane.presses)
    return [`the server's ${GUNS[i]} came back to Ready ${made} times in ${lane.presses} `
      + `${lane.name} presses, so the fixture is invalid`];
  return seen.filter(([, was, now]) => now - was !== made).map(([name, was, now]) =>
    `${name} ran ${GUNS[i]}'s Ready entry ${now - was} times for ${made} ${lane.name} returns`);
}

// [Kaori-Chani] Each member's count of each gun, its holder the activator.
async function readCounts(set) {
  const counts = new Map([set.server, ...set.clients].map((m) => [m, []]));
  for (const by of set.clients.slice(0, GUNS.length)) {
    const logs = await runSteps(set, [{ script: 1, tags: ["n"] }], { by });
    for (const [m, l] of logs) counts.get(m).push(countIn(l.n));
  }
  return counts;
}

async function press(set, holder, lane) {
  const sc = set.server.c;
  for (let i = 0; i < lane.presses; ++i) {
    if (lane.held) {
      await cap.exec(holder.c, `+${lane.button}`, { quietMs: 60 });
      await cap.waitTics(sc, HOLD_TICS);
      await cap.exec(holder.c, `-${lane.button}`, { quietMs: 60 });
    } else await cap.send(holder.c, tapLine(lane.button));
    await cap.waitTics(sc, HOLD_TICS);
  }
  await cap.waitTics(sc, SETTLE_TICS);
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, holders = set.clients.slice(0, GUNS.length);
  for (const [i, m] of holders.entries()) {
    await cap.exec(m.c, `give ${GUNS[i]}`);
    await cap.waitTics(sc, SETTLE_TICS);
    await cap.exec(m.c, `use ${GUNS[i]}`);
  }
  await cap.waitTics(sc, SWITCH_TICS + RAISE_TICS, { timeoutMs: 60000 });
  const joiner = await addClient(set, { role: "latejoin", lag: Number(config.joinLag) || 0 });
  await cap.waitTics(joiner.c, RAISE_TICS + SETTLE_TICS, { timeoutMs: 60000 });
  let was = await readCounts(set);
  const watching = GUNS.map((_, i) => watchers(set.clients, i)), notes = [];
  const faults = GUNS.flatMap((_, i) => raiseFaults(i, was.get(set.server)[i],
    watching[i].map((m) => [who(m), was.get(m)[i]])));
  const row = (counts) => [set.server, ...set.clients]
    .map((m) => `${who(m)} ${counts.get(m).join("/")}`).join(", ");
  notes.push(`raised: ${row(was)}`);
  for (const lane of LANES) {
    for (const m of holders) await press(set, m, lane);
    const now = await readCounts(set);
    // [Kaori-Chani] Legacy runs the shots on each client's own clock, so they are reported there.
    if (atLevel3(config)) faults.push(...GUNS.flatMap((_, i) => laneFaults(lane, i,
      [was.get(set.server)[i], now.get(set.server)[i]],
      watching[i].map((m) => [who(m), was.get(m)[i], now.get(m)[i]]))));
    notes.push(`${lane.name}: ${row(now)}`);
    was = now;
  }
  const r = result(label, faults, atLevel3(config)
    ? "each watcher ran a gun's Ready entry once as raised, and once each time it came back"
    : "each watcher ran a gun's Ready entry once as raised");
  return { ...r, line: `${r.line}; Ready entries run, ${GUNS.join("/")}: ${notes.join("; ")}` };
}

// [Kaori-Chani] Legacy is the control, whose joiner ends each raise itself.
const seats = { players: GUNS.length };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3ping100", ...seats, lag: "100", joinLag: 100, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweaponraise", wad: buildWeaponRaisePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
