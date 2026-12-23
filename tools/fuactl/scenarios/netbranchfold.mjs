// [Kaori-Chani] A stepper moving a unit a tic behind every client, past the near cone, whose state
// ACS switches every CYCLE tics, while a crowd near the starts spends each frame's MAXBYTES, so its
// position waits for the refresh band and only the events, sent first, carry its moves: exit 0
// when each switch's branch event, which carries where it stood, moves the drawn stepper most of
// the way there within SETTLE tics, as a mirror smoothed at fua_csnap_smooth_entities 2 held its
// old spot until the next record (B.51), the default smoothing the control.
//
// usage:  node scenarios/netbranchfold.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const STEPPER = "ZxBranchStepper", STEPPER_ED = 20610, STEPPER_TID = 50;
export const FILLER = "ZxBranchFiller", FILLER_ED = 20611;
// [Kaori-Chani] The crowd's columns and rows, inside the near cone of every start, so each record
// ranks in a distance band, drained before the cosmetic band the stepper's falls to.
export const CROWD_XS = Array.from({ length: 12 }, (_, i) => 640 + 48 * i);
export const CROWD_YS = Array.from({ length: 8 }, (_, i) => 1360 + 48 * i);
// [Kaori-Chani] The frame's budget, which the crowd's records, several bytes each, outspend.
export const MAXBYTES = 256;
// [Kaori-Chani] The crowd's speed and the tics of each leg, east then west, in step so none blocks.
export const FILLER_SPEED = 2, FILLER_LEG = 35;
// [Kaori-Chani] The sprites of the stepper's two states, each standing for good.
export const WALK_SPRITE = "POSS", MARK_SPRITE = "BAL1";
// [Kaori-Chani] The stepper's start, and the starts north of it facing north, past the near cone.
export const STEPPER_X = 256, STEPPER_Y = 256, START_Y = 1856, START_XS = [1024, 1280, 768];
// [Kaori-Chani] The tics before the first switch, so a refresh lands after the first move's
// teleport, from one switch to the next, and from a switch to the one back.
export const FIRST = 90, CYCLE = 53, MARK_TICS = 8;
// [Kaori-Chani] The tics after a switch shows that its move is read, the share of it drawn by then,
// the jumps judged and how many must be.
export const SETTLE = 6, COVER = 0.75, MIN_JUMP = 12, MAX_JUMP = 100, MIN_TRIALS = 3;
// [Kaori-Chani] The tics read from the puke, six switches and the last one's settling.
export const READ_TICS = FIRST + 6 * CYCLE + 2 * SETTLE;
export const STRINGS = ["Mark", "Spawn"];

export const DECORATE = `
Actor ${FILLER} ${FILLER_ED}
{
  Radius 8
  Height 16
  States
  {
  Spawn:
    TROO ${"A".repeat(FILLER_LEG)} 1 A_ChangeVelocity(${FILLER_SPEED}, 0, 0, CVF_REPLACE)
    TROO ${"A".repeat(FILLER_LEG)} 1 A_ChangeVelocity(${-FILLER_SPEED}, 0, 0, CVF_REPLACE)
    Loop
  }
}

Actor ${STEPPER} ${STEPPER_ED}
{
  Radius 16
  Height 56
  +NOGRAVITY
  States
  {
  Spawn:
    ${WALK_SPRITE} A -1
    Loop
  Mark:
    ${MARK_SPRITE} A -1
    Loop
  }
}
`;

const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);

// [Kaori-Chani] Puked: the stepper moves a unit east every tic, each move continuing the last so
// none after the first is a teleport.
export function stepScript(start) {
  const s = new AcsScript();
  s.label("loop").emit(...push(STEPPER_TID, STEPPER_TID), PCD.GETACTORX, ...push(65536), PCD.ADD,
    ...push(STEPPER_TID), PCD.GETACTORY, ...push(STEPPER_TID), PCD.GETACTORZ, ...push(0),
    PCD.SETACTORPOSITION, PCD.DROP, PCD.DELAYDIRECT, 1);
  s.jump(PCD.GOTO, "loop");
  return s.words(start);
}

// [Kaori-Chani] Puked: after FIRST tics the stepper switches to Mark, and MARK_TICS on back, every
// CYCLE tics.
export function switchScript(start) {
  const s = new AcsScript();
  s.emit(PCD.DELAYDIRECT, FIRST);
  s.label("loop").emit(...push(STEPPER_TID, STRINGS.indexOf("Mark"), 0), PCD.SETACTORSTATE,
    PCD.DROP, PCD.DELAYDIRECT, MARK_TICS, ...push(STEPPER_TID, STRINGS.indexOf("Spawn"), 0),
    PCD.SETACTORSTATE, PCD.DROP, PCD.DELAYDIRECT, CYCLE - MARK_TICS);
  s.jump(PCD.GOTO, "loop");
  return s.words(start);
}

export function buildFoldMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START_XS[0], y: START_Y, angle: 90, type: 1 });
  addPlayerStarts(m, START_XS.slice(1).map((x) => [x, START_Y]));
  m.thing({ x: STEPPER_X, y: STEPPER_Y, angle: 0, type: STEPPER_ED, id: STEPPER_TID });
  for (const y of CROWD_YS) {
    for (const x of CROWD_XS) m.thing({ x, y, angle: 0, type: FILLER_ED });
  }
  return m;
}

export function buildFoldPk3() {
  const behavior = acsScripts([{ code: stepScript, type: SCRIPT.CLOSED, number: 1 },
    { code: switchScript, type: SCRIPT.CLOSED, number: 2 }], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFoldMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The stepper's row in one read, a mirror's where the snapshot draws one.
export function stepperIn(rows) {
  const mine = (rows || []).filter((r) => r.c === STEPPER);
  return mine.find((r) => r.mirror) || mine[0] || null;
}

const marked = (r) => !!r && String(r.sprite || "").startsWith(MARK_SPRITE);

// [Kaori-Chani] The reads where the stepper first shows Mark after a read showing it walking.
export function switchesIn(reads) {
  const at = [];
  for (let i = 1; i < reads.length; i++) {
    const before = stepperIn(reads[i - 1]), now = stepperIn(reads[i]);
    if (before && !marked(before) && marked(now)) at.push(i);
  }
  return at;
}

// [Kaori-Chani] Each switch a machine drew against the server's: the drawn x a read before it,
// SETTLE reads after, and the x the server switched at, which its branch event carries.
export function trialsOf(reads, serverXs) {
  return switchesIn(reads).slice(0, serverXs.length).map((i, k) => {
    const x0 = stepperIn(reads[i - 1]).x;
    const late = (i + SETTLE < reads.length) ? stepperIn(reads[i + SETTLE]) : null;
    const jump = serverXs[k] - x0;
    return { k, jump, cover: late ? (late.x - x0) / jump : null };
  });
}

// [Kaori-Chani] What is wrong with the server's switches: too few, or the stepper not moving.
export function serverFaults(serverXs) {
  const faults = [];
  if (serverXs.length < MIN_TRIALS + 2) {
    faults.push(`the stepper switched ${serverXs.length} times, not the ${MIN_TRIALS + 2} or more `
      + "the reads cover, so the fixture is invalid");
  }
  for (let k = 1; k < serverXs.length; k++) {
    if (Math.abs(serverXs[k] - serverXs[k - 1] - CYCLE) > 2) {
      faults.push(`the stepper moved ${serverXs[k] - serverXs[k - 1]} units between switches, not `
        + `${CYCLE}, so the fixture is invalid`);
      break;
    }
  }
  return faults;
}

// [Kaori-Chani] What is wrong with one machine's drawn switches: too few jumps to judge, or a jump
// drawn under COVER of the way SETTLE tics on.
export function trialFaults(trials) {
  const judged = trials.filter((t) => (t.cover !== null) && (t.jump >= MIN_JUMP)
    && (t.jump <= MAX_JUMP));
  const faults = [];
  if (judged.length < MIN_TRIALS) {
    faults.push(`only ${judged.length} switches jumped the drawn stepper ${MIN_JUMP} to `
      + `${MAX_JUMP} units, as the crowd did not hold its records back, so the fixture is `
      + "invalid");
  }
  for (const t of judged.filter((t) => t.cover < COVER)) {
    faults.push(`switch ${t.k + 1} drew ${(t.cover * 100).toFixed(0)}% of a `
      + `${t.jump.toFixed(1)}-unit jump ${SETTLE} tics after its frame showed, under `
      + `${COVER * 100}%`);
  }
  return faults;
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000, mirrors: true });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push(reply.actors || []);
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

export async function judgeNetplay(set, label) {
  const observers = set.clients.filter((c) => c.role === "observer");
  // [Kaori-Chani] Sent, not exec'd, since a server printing its stats never goes quiet.
  await cap.send(set.server.c, "puke 1");
  await cap.send(set.server.c, "puke 2");
  const members = [set.server, ...observers];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const serverXs = switchesIn(reads[0]).map((i) => stepperIn(reads[0][i]).x);
  const faults = serverFaults(serverXs).map((f) => `${who(set.server)}: ${f}`);
  const covers = [];
  if (!faults.length) {
    observers.forEach((m, i) => {
      const trials = trialsOf(reads[i + 1], serverXs);
      covers.push(trials.map((t) => (t.cover === null) ? "-" : t.cover.toFixed(2)).join(" "));
      faults.push(...trialFaults(trials).map((f) => `${who(m)}: ${f}`));
    });
  }
  return result(label, faults, `each switch's move was drawn ${COVER * 100}% of the way within `
    + `${SETTLE} tics (${covers.join("; ")})`);
}

// [Kaori-Chani] Level 3 at MAXBYTES, at the default smoothing, which takes the move at once on
// either side of the fix, and with every stepped ghost smoothed, which held it before.
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_maxbytes: MAXBYTES } },
  { name: "snap3stepped", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_maxbytes: MAXBYTES },
    clientCvars: { fua_csnap_smooth_entities: 2 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netbranchfold", wad: buildFoldPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
