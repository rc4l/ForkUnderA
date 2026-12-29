// [Kaori-Chani] A missile flies on through two lost place updates in a row: exit 0 when, at level 3
// and 100 ms, no client held one in mid-air for want of a newer place over cuts of 30 tics.
// [Kaori-Chani] The server sends a straight missile's place every 15 tics, so a cut of 30 loses two
// of each one's, and a send lost near its end puts the next off by up to 14 more. The missiles
// leave 4 tics apart, all still flying after the last cut, and a client counts the frames it holds
// one at the end of its carry ("FROZEN at cap").
//
// usage:  node scenarios/netmissilecarry.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { serverReport } from "./netdeathloss.mjs";
import { pausesIn } from "./netposeframe.mjs";
import { droppedIn } from "./netlinkcut.mjs";

export const MISSILE = "ZxCarryShot", SPOT_TID = 31, MAP_SPOT = 9001;
export const HALL = 4096, SPOT_X = 64, SPEED = 10, SHOTS = 16, APART = 4;
// [Kaori-Chani] From the puke to the first shot; and the cuts: from the first shot to the first,
// their tics, the tics from one to the next, and how many.
export const LEAD = 40, CUT_FROM = 90, CUT = 30, CUT_EVERY = 80, CUTS = 3;
// [Kaori-Chani] The tics after the last cut a client's report is still waited for.
export const AFTER = 45;

// [Kaori-Chani] Two frames, as a client's report of its missiles waits for some animation to count.
export const DECORATE = `
Actor ${MISSILE}
{
  Projectile
  Radius 6
  Height 8
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    BAL1 AB 4
    Loop
  Death:
    BAL1 CDE 6
    Stop
  }
}
`;

const shot = [SPOT_TID, 0, 0, SPEED * 8, 0, 0, 0].flatMap((v) => [PCD.PUSHNUMBER, v])
  .concat(PCD.SPAWNPROJECTILE);
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, args: 1, code: (at) => new AcsScript()
    .label("wait").emit(PCD.TIMER, PCD.PUSHSCRIPTVAR, 0, PCD.GE).jump(PCD.IFGOTO, "go")
    .emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "wait").label("go")
    .emit(...Array.from({ length: SHOTS }, () => [...shot, PCD.DELAYDIRECT, APART]).flat(),
      PCD.TERMINATE).words(at) },
];

export function buildCarryPk3() {
  const m = new UdmfMap();
  m.room(0, 0, HALL, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 1536, y: 640, angle: 270, type: 1 });
  addPlayerStarts(m, [[1792, 640], [2048, 640], [2304, 640]]);
  m.thing({ x: SPOT_X, y: 256, height: 32, angle: 0, type: MAP_SPOT, id: SPOT_TID });
  const behavior = acsScripts(SCRIPTS, [MISSILE]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] A client's reports together: the frames it carried a missile, and held one at the
// end of its carry, with the carry's ms.
export function carriedIn(log) {
  let extrap = 0, frozen = 0, ms = null;
  const re = /\[snap\] missiles: [^\n]*?(\d+) extrap, (\d+) FROZEN at cap (\d+)ms/g;
  for (const m of String(log).matchAll(re)) {
    extrap += Number(m[1]);
    frozen += Number(m[2]);
    ms = Number(m[3]);
  }
  return { extrap, frozen, ms };
}

export function carryFaults({ extrap, frozen, ms }) {
  if (!extrap) return ["it reported no missile carried"];
  return frozen ? [`it held missiles in mid-air for ${frozen} of ${extrap} frames, carried `
    + `${ms} ms`] : [];
}

// [Kaori-Chani] The run's own fault: cuts that lost less than their tics of the clients' datagrams.
export const cutFaults = (dropped, clients) => (dropped >= CUTS * CUT * clients) ? []
  : [`the cuts lost ${dropped ?? "no reported"} datagrams, not ${CUTS * CUT * clients}`];

export async function judgeNetplay(set, label) {
  const sc = set.server.c, faults = [], figures = [];
  await serverReport(set);
  await cap.exec(sc, "fua_snap_stats 600", { quietMs: 60 });
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_csnap_pauselog 1", { quietMs: 60 });
    await cap.exec(m.c, "fua_snap_stats 1", { quietMs: 60 });
  }
  const from = set.clients.map((m) => readEngineLog(m.inst).length);
  const at = Number((await sc.rpc("sim.tic")).leveltime) + LEAD;
  await cap.exec(sc, `fua_snap_debug_cutevery ${CUT_EVERY}`, { quietMs: 40 });
  await cap.exec(sc, `fua_snap_debug_cutfrom ${at + CUT_FROM}`, { quietMs: 40 });
  await cap.exec(sc, `fua_snap_debug_cut ${CUT}`, { quietMs: 40 });
  await cap.exec(sc, `puke 1 ${at}`, { quietMs: 40 });
  const last = CUT_FROM + ((CUTS - 1) * CUT_EVERY) + CUT;
  const now = Number((await sc.rpc("sim.tic")).leveltime);
  await cap.waitTics(sc, at + last + AFTER - now);
  const logs = set.clients.map((m, k) => readEngineLog(m.inst).slice(from[k]));
  const dropped = droppedIn(await serverReport(set));
  for (const name of ["fua_snap_debug_cut", "fua_snap_stats"]) {
    await cap.exec(sc, `${name} 0`, { quietMs: 40 });
  }
  faults.push(...cutFaults(dropped, set.clients.length));
  set.clients.forEach((m, k) => {
    const c = carriedIn(logs[k]);
    faults.push(...carryFaults(c).map((f) => `${who(m)}: ${f}`));
    const pauses = pausesIn(logs[k]);
    figures.push(`${who(m)} ${c.frozen} of ${c.extrap} frames held, carried ${c.ms} ms`
      + (pauses && `, paused: ${pauses}`));
  });
  const told = `${dropped} datagrams lost in cuts of ${CUT} tics; ${figures.join("; ")}`;
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${told})`, failed: 1 }
    : { line: `PASS ${label}: ${told}`, failed: 0 };
}

export const CONFIGS = [{ name: "snap3ping100cut30", players: 1, observers: 1, lag: "100",
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netmissilecarry", wad: buildCarryPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
