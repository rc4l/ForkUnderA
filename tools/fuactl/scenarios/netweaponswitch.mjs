// [Kaori-Chani] What a weapon's Ready entry writes on a client that watches another player switch
// to it. Two guns jump by a chance the server alone rolls: one in its Select, to a raise slower
// than the one the watcher starts on, whose own is over with the server's still to come, and one in
// Ready's head, whose jump comes after a watcher a tic or more ahead of it has reached it. Exit 0
// when the observer runs a gun's Ready entry once for each time the server's gun is raised.
//
// usage:  node scenarios/netweaponswitch.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { withNetCopies, addPlayerStarts, runSteps, result, who } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { gun, countIn, SCRIPTS, STRINGS } from "./netweaponraise.mjs";

export const BRANCH = "ZxBranchRaise", HEAD = "ZxHeadRaise", START = "Pistol";
// [Kaori-Chani] A raise is 96 units: half of it a step, each slower step after a wait.
export const STEP = 48, WAIT_TICS = 20;
// [Kaori-Chani] A gun's switches, each as many tics as lower the start weapon and raise the gun,
// with the link's delay, and those that bring the start weapon back.
// [Doruk-Aksoy] Twelve of each, as about one raise in nine was missed on a lagged or jittered link.
export const LOWER_TICS = 16, MARGIN_TICS = 25;
export const LANES = [
  { name: "raise", gun: BRANCH, switches: 12, tics: LOWER_TICS + 2 * (WAIT_TICS + 1) + MARGIN_TICS },
  { name: "head", gun: HEAD, switches: 12, tics: 2 * LOWER_TICS + MARGIN_TICS, chance: true },
];
export const BACK_TICS = 2 * LOWER_TICS + MARGIN_TICS;

const step = `TNT1 A 1 A_Raise(${STEP})`, wait = `TNT1 A ${WAIT_TICS}`;
// [Kaori-Chani] A client takes no A_Jump itself: past the branch gun's it raises one step and
// waits, and past the head gun's it comes back to Ready each tic until it is told of the jump.
export const DECORATE = gun(BRANCH, [], 'TNT1 A 0 A_Jump(256, "Rise")', step,
  `TNT1 A ${2 * WAIT_TICS}`, "Loop", "Rise:", wait, step, wait, step)
  + gun(HEAD, ['TNT1 A 0 A_Jump(256, "Up")', "TNT1 A 1 A_WeaponReady", "Goto Ready"],
    "TNT1 A 1 A_Raise");

export function buildWeaponSwitchPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 256, angle: 90, type: 1 });
  addPlayerStarts(m, [[576, 256], [448, 640], [576, 640]]);
  const behavior = acsScripts(withNetCopies(SCRIPTS, [1]), STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] What is wrong with a lane, from the counts before and after it: the server ran the
// gun's Ready entry once a switch, or the fixture is invalid, and the observer as often.
export function switchFaults(lane, server, seen) {
  const made = server[1] - server[0], ran = seen[1] - seen[0];
  if (made !== lane.switches)
    return [`the server ran ${lane.gun}'s Ready entry ${made} times in ${lane.switches} switches, `
      + "so the fixture is invalid"];
  return ran === made ? []
    : [`the observer ran ${lane.gun}'s Ready entry ${ran} times in ${made} switches`];
}

// [Kaori-Chani] Each member's count, the guns' holder the activator.
async function readCounts(set) {
  const logs = await runSteps(set, [{ script: 1, tags: ["n"] }], { by: set.clients[0] });
  return new Map([...logs].map(([m, l]) => [m, countIn(l.n)]));
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, [holder, observer] = set.clients, faults = [], notes = [];
  for (const lane of LANES) {
    await cap.exec(holder.c, `give ${lane.gun}`);
    await cap.waitTics(sc, BACK_TICS);
    await cap.exec(holder.c, `use ${START}`);
    await cap.waitTics(sc, BACK_TICS);
    const was = await readCounts(set);
    for (let i = 0; i < lane.switches; ++i) {
      await cap.exec(holder.c, `use ${lane.gun}`, { quietMs: 60 });
      await cap.waitTics(sc, lane.tics);
      await cap.exec(holder.c, `use ${START}`, { quietMs: 60 });
      await cap.waitTics(sc, BACK_TICS);
    }
    const now = await readCounts(set), ran = (m) => [was.get(m), now.get(m)];
    // [Kaori-Chani] A legacy client comes back to the head gun's Ready until it is told, so there
    // it is reported.
    if (!lane.chance || atLevel3(config))
      faults.push(...switchFaults(lane, ran(set.server), ran(observer)));
    notes.push(`${lane.name}, ${lane.switches} switches: ` + [set.server, ...set.clients]
      .map((m) => `${who(m)} ${now.get(m) - was.get(m)}`).join(", "));
  }
  const r = result(label, faults, "the observer ran a gun's Ready entry once a switch");
  return { ...r, line: `${r.line}; Ready entries run: ${notes.join("; ")}` };
}

// [Kaori-Chani] Legacy is the control; level 3 is judged on a LAN, at 100 ms, and with the
// observer's link jittered, about half of whose switches ran the head gun's entry again.
const seats = { players: 1, observers: 1 };
export const JITTER_MS = 100;
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3ping100", ...seats, lag: "100,100", serverCvars: level3 },
  { name: "snap3jitter", ...seats, jitter: `0,${JITTER_MS}`, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweaponswitch", wad: buildWeaponSwitchPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
