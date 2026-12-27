// [Kaori-Chani] A link cut around a missile's hit loses neither its Death nor its stop: exit 0
// when, at level 3 and 100 ms, every client shows each missile's Death and none drawn past its hit,
// with each hit in the middle of a cut of 10 tics or of 35.
// [Kaori-Chani] The server destroys a missile whose Death is one zero-tic state as it hits, so only
// a last record tells of it, whose copies such a cut can lose together. A mirror waits at the hit
// for one, from the first tic heard after the cut; counted from the hit, a long cut uses that up.
// [Kaori-Chani] fua_snap_debug_cut loses every snapshot and ack for so many of the level's tics.
// The shots leave on tics of its clock too, and the server logs each hit's, which says if the cut
// was around it.
//
// usage:  node scenarios/netlinkcut.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { endsReport, serverReport } from "./netdeathloss.mjs";

export const MISSILE = "ZxCutGone", MARK = "ZxCutMark", TARGET = "ZxCutTarget", TARGET_ED = 20551;
export const SPOT_TID = 31, MAP_SPOT = 9001, SPOT_X = 128, LANE_Y = 256, TARGET_X = 768;
export const TARGET_RADIUS = 20, RADIUS = 6, SPEED = 20, SHOTS = 4;
// [Kaori-Chani] Where it hits, and how far past there a mirror's place may be read: it stops at the
// contact, which can be past the server's last step, and the wire rounds both.
export const HIT_X = TARGET_X - TARGET_RADIUS - RADIUS, PAST_SLACK = 9;
// [Kaori-Chani] The tics between two shots, past a cut and a record's three seconds; from the puke
// to the first; and a flight's, its first on the tic it is fired.
export const GAP = 150, LEAD = 70, FLIGHT = Math.ceil((HIT_X - SPOT_X) / SPEED);
export const HIT_SCRIPT = 2, STRINGS = [MISSILE, "zxcuthit "];
// [Kaori-Chani] The least of a cut's tics on each side of a hit.
export const AROUND = 3;

export const DECORATE = `
Actor ${MISSILE}
{
  Projectile
  Radius ${RADIUS}
  Height 8
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    TNT1 A 0 ACS_ExecuteAlways(${HIT_SCRIPT}, 0)
    TNT1 A 0 A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Stop
  }
}

Actor ${MARK}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ${TARGET} ${TARGET_ED}
{
  Radius ${TARGET_RADIUS}
  Height 56
  Health 100000
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  }
}
`;

const shot = [SPOT_TID, 0, 0, SPEED * 8, 0, 0, 0].flatMap((v) => [PCD.PUSHNUMBER, v])
  .concat(PCD.SPAWNPROJECTILE);
// [Kaori-Chani] The shots, from the level's tic it is puked with on; and each hit's own, logged.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, args: 1, code: (at) => new AcsScript()
    .label("wait").emit(PCD.TIMER, PCD.PUSHSCRIPTVAR, 0, PCD.GE).jump(PCD.IFGOTO, "go")
    .emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "wait").label("go")
    .emit(...Array.from({ length: SHOTS }, () => [...shot, PCD.DELAYDIRECT, GAP]).flat(),
      PCD.TERMINATE).words(at) },
  { number: HIT_SCRIPT, type: SCRIPT.CLOSED, code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, 1,
    PCD.PRINTSTRING, PCD.TIMER, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] },
];

export function buildCutMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 512, angle: 270, type: 1 });
  addPlayerStarts(m, [[640, 512], [832, 512], [1024, 512]]);
  m.thing({ x: SPOT_X, y: LANE_Y, height: 32, angle: 0, type: MAP_SPOT, id: SPOT_TID });
  m.thing({ x: TARGET_X, y: LANE_Y, angle: 180, type: TARGET_ED });
  return m;
}

export function buildCutPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildCutMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A cut of `tics` around each hit of shots from the level's tic `at` on.
export const cutCvars = (tics, at) => ({ fua_snap_debug_cutevery: GAP,
  fua_snap_debug_cutfrom: at + FLIGHT - Math.floor(tics / 2), fua_snap_debug_cut: tics });

export const hitsIn = (log) => [...String(log).matchAll(/zxcuthit (\d+)/g)]
  .map((m) => Number(m[1]));

// [Kaori-Chani] The run's own faults: a hit missing or off the middle of its cut, or a cut that
// lost less than its tics of each client's snapshots.
export function runFaults(hits, cutFrom, tics, dropped, clients) {
  const faults = [];
  if (hits.length !== SHOTS) faults.push(`the server logged ${hits.length} hits, not ${SHOTS}`);
  const off = hits.map((h) => (h - cutFrom) % GAP)
    .filter((k) => (k < AROUND) || (k >= tics - AROUND));
  if (off.length) faults.push(`${off.length} hits fell on tics ${off.join(", ")} of their cuts`);
  if (!(dropped >= SHOTS * tics * clients)) {
    faults.push(`the cuts lost ${dropped ?? "no reported"} datagrams, not `
      + `${SHOTS * tics * clients}`);
  }
  return faults;
}

// [Kaori-Chani] A client's: a Death missing or run twice, or a missile drawn past its hit.
export function clientFaults(marks, drawn) {
  const faults = [], far = drawn.map((d) => d.furthest[1] - HIT_X);
  if (marks !== SHOTS) faults.push(`it shows ${marks} of the ${SHOTS} missiles' Deaths`);
  if (drawn.length < SHOTS) faults.push(`it drew ${drawn.length} of ${SHOTS} missiles`);
  const past = far.filter((x) => x > PAST_SLACK);
  if (past.length) {
    faults.push(`it drew ${past.length} past their hit, by ${Math.max(...past).toFixed(0)} units `
      + "at most");
  }
  return faults;
}

export const droppedIn = (log) => {
  const m = String(log).match(/, cut \d+ \((\d+) dropped\)/);
  return m ? Number(m[1]) : null;
};

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c, inst = set.server.inst, faults = [], figures = [];
  for (const m of set.clients) await cap.exec(m.c, "fua_missile_report reset", { quietMs: 60 });
  await serverReport(set);
  await cap.exec(sc, "fua_snap_stats 600", { quietMs: 60 });
  const from = readEngineLog(inst).length;
  const at = Number((await sc.rpc("sim.tic")).leveltime) + LEAD, cut = cutCvars(config.cut, at);
  for (const [name, value] of Object.entries(cut)) {
    await cap.exec(sc, `${name} ${value}`, { quietMs: 40 });
  }
  await cap.exec(sc, `puke 1 ${at}`, { quietMs: 40 });
  await cap.waitTics(sc, LEAD + (SHOTS * GAP));
  const { text } = await endsReport(set), log = readEngineLog(inst).slice(from);
  for (const name of ["fua_snap_debug_cut", "fua_snap_stats"]) {
    await cap.exec(sc, `${name} 0`, { quietMs: 40 });
  }
  const hits = hitsIn(log), dropped = droppedIn(log);
  faults.push(...runFaults(hits, cut.fua_snap_debug_cutfrom, config.cut, dropped,
    set.clients.length));
  for (const m of set.clients) {
    const marks = (await actorRows(m.c, { all: true })).filter((r) => r.c === MARK).length;
    const said = parseConsoleJson(await cap.exec(m.c, "fua_missile_report drawn",
      { quietMs: 200 }));
    const drawn = (said?.drawn ?? []).filter((d) => d.name === MISSILE);
    faults.push(...clientFaults(marks, drawn).map((f) => `${who(m)}: ${f}`));
    figures.push(`${who(m)} ${marks} Deaths, drawn ${drawn.map((d) =>
      (d.furthest[1] - HIT_X).toFixed(1)).join(" ")} units past the hit`);
  }
  const told = `${dropped} datagrams lost in cuts of ${config.cut} tics, the hits on tics `
    + `${hits.map((h) => (h - cut.fua_snap_debug_cutfrom) % GAP).join(" ")} of them; ${text}; `
    + figures.join("; ");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${told})`, failed: 1 }
    : { line: `PASS ${label}: ${told}`, failed: 0 };
}

const link = { players: 1, observers: 1, lag: "100",
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } };
export const CONFIGS = [{ name: "snap3ping100cut10", ...link, cut: 10 },
  { name: "snap3ping100cut35", ...link, cut: 35 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netlinkcut", wad: buildCutPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
