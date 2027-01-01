// [MGOOOOOO] The last instant frames of an actor that a client can't work out from its last record: exit 0 when each client still makes their effects once each, where and when the server's ran, and none the server never ran.
// [MGOOOOOO] One that goes elsewhere in them, at once, back against its flight or lap by lap, one that removes itself, one with more of them than a client walks, one a script sent to a label that jumps past an effect, one that goes elsewhere a tic after a jump no client can draw, one that goes round in one timed frame first, a missile that ends in flight and one that ends dead, and a Death that goes round more often in one tic than a record tells.
//
// usage:  node scenarios/netlastways.mjs [port]
import { PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { buildFramesPk3, CONFIGS as LAST_CONFIGS, CUT_AT, endText, judgeFrames, lastText, mark, MORE_SCRIPT, SAID, said, spawns, SPOTS, STAY, TIMED } from "./netlastframes.mjs";

// [MGOOOOOO] How far up one goes, past what a marker rises in the tics it may be late, how many frames lead to one's effect, and how often one goes round.
export const UP = 40, FRAMES = 70, LAPS = 20;
// [MGOOOOOO] And how far to a side, which shows where one was made however late it may be.
export const SIDE = 12;
// [MGOOOOOO] And how fast one rises that is put back in its last tic, and how far one climbs a lap, in how many.
export const RISE = 9, STEP = 24, STEPS = 4;
const round = (c) => `${said(TIMED)}    TNT1 A 0 ${mark(TIMED)}\n  Lap:\n${endText(c.end)}`;
// [MGOOOOOO] A jump no client can draw, whose ways both make C past the same frames, one of them another effect first.
const asks = (then, one = "B") => ["A", 'A_JumpIf(random(0, 1) == 0, "Go")', one, ...then, "C", "Stop", "Go:", ...then, "C", "Stop"];
// [MGOOOOOO] Past a tic's rest it goes a side off in its last tic.
const rests = (c) => lastText(c).replaceAll("TNT1 A 0 Rest", "TNT1 A 1");
// [MGOOOOOO] One that rises a unit a tic from 64 in one timed frame, till that sends it to its end: how high, past the 70 tics a client is left without word of its state, and in how many rounds of a tic.
export const LAPS_TO = 160, ROUNDS = 9;
const laps = (frame) => (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}\n    TNT1 A 0 A_ChangeVelocity(0, 0, 1, CVF_REPLACE)\n  Lap:\n    ${frame}\n    Loop\n  Go:\n${endText(c.end)}`;
const trail = laps(`BAL1 D 1 { ${spawns(`${SAID}B`, "SXF_NOCHECKPOSITION")}; ${mark("B")}; return A_JumpIf(z >= ${64 + ROUNDS - 1}, "Go"); }`);
// [MGOOOOOO] One that flies for so many tics first, at such a speed along, or thrown up to fall, and how many tics that one's end takes.
export const FLOWN = 9, SPEED = 12, LOFT = 10, FALLS = 3;
const flies = (along, up, falls) => (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}\n${falls ? '    TNT1 A 0 A_ChangeFlag("NOGRAVITY", 0)\n' : ""}    BAL1 D ${FLOWN} A_ChangeVelocity(${along}, 0, ${up}, CVF_REPLACE)\n${endText(c.end).replaceAll("TNT1 A 0 Rest", "TNT1 A 1")}`;
// [MGOOOOOO] One that comes down from 64 at such speeds, whose Death begins with a tic's rest and takes some more after its jump.
export const DOWN = 8, FAST = 24, STRUCK = (64 / DOWN) * FAST, LYING = 3;
const strikes = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}\n    BAL1 D -1 A_ChangeVelocity(${FAST}, 0, -${DOWN}, CVF_REPLACE)\n    Stop\n  Death:\n    BAL1 E 1\n${endText(c.end).replaceAll("TNT1 A 0 Rest", "TNT1 A 1")}`;
// [MGOOOOOO] The first can't be a puff, as LineAttack takes the first string of a script for none.
export const CASES = [
  { name: "long", kind: "barrel", end: [...Array(FRAMES).fill(""), "A", "Stop"], ways: ["A"] },
  { name: "moved", kind: "puff", side: { A: SIDE }, end: [`A_Warp(AAPTR_DEFAULT, ${SIDE}, 0, ${UP}, 0, WARPF_NOCHECKPOSITION | WARPF_ABSOLUTEOFFSET)`, "A", "Stop"], ways: ["A"] },
  { name: "back", kind: "trail", last: `BAL1 D ${STAY} A_ChangeVelocity(0, 0, ${RISE}, CVF_REPLACE)`, end: [`A_Warp(AAPTR_DEFAULT, 0, 0, -${2 * RISE - 2}, 0, WARPF_NOCHECKPOSITION)`, "A", "Stop"], ways: ["A"] },
  { name: "climbs", kind: "barrel", own: "  +NOGRAVITY\n  var int user_lap;\n", end: ["Lap:", "A", `A_Warp(AAPTR_DEFAULT, 0, 0, ${STEP}, 0, WARPF_NOCHECKPOSITION)`, 'A_SetUserVar("user_lap", user_lap + 1)', `A_JumpIf(user_lap < ${STEPS}, "Lap")`, "Stop"], ways: ["A".repeat(STEPS)] },
  { name: "gone", kind: "barrel", end: ["A", "Thing_Remove(0)", "Stop"], ways: ["A"] },
  { name: "sent", kind: "puff", last: `BAL1 D ${STAY} ACS_ExecuteAlways(${MORE_SCRIPT}, 0)`, end: ["A", "Stop", "Quiet:", 'A_Jump(256, "Gone")', "B", "Stop", "Gone:", "", "Stop"], ways: [""] },
  // [MGOOOOOO] What it makes before its last tic goes the way its last record tells, and what in that one message by message.
  { name: "asked", kind: "barrel", side: { C: SIDE }, text: rests, end: asks(["Rest", `A_Warp(AAPTR_DEFAULT, ${SIDE}, 0, 0, 0, WARPF_NOCHECKPOSITION | WARPF_ABSOLUTEOFFSET)`]), ways: ["ABC", "AC"], blind: true },
  // [MGOOOOOO] A timed frame that goes round for longer than a client is told of its state, and one with an effect that ends elsewhere.
  { name: "laps", kind: "trail", text: laps(`BAL1 D 2 A_JumpIf(z >= ${LAPS_TO}, "Go")`), end: ["A", "Stop"], ways: ["A"] },
  { name: "trails", kind: "trail", side: { A: SIDE }, runsOn: "B", text: trail, end: [`A_Warp(AAPTR_DEFAULT, ${SIDE}, 0, 0, 0, WARPF_NOCHECKPOSITION | WARPF_ABSOLUTEOFFSET)`, "A", "Stop"], ways: [`A${"B".repeat(ROUNDS)}`] },
  // [MGOOOOOO] And one that rests a tic after the jump that lets it out.
  { name: "waits", kind: "trail", runsOn: "B", text: (c) => trail(c).replaceAll("TNT1 A 0 Rest", "TNT1 A 1"), end: ["Rest", "A", "Stop"], ways: [`A${"B".repeat(ROUNDS)}`] },
  // [MGOOOOOO] And a missile that ends by itself in flight, one that has flown for a while and is put aside, and one that falls and turns.
  { name: "flier", kind: "trail", own: "  +MISSILE\n", side: { C: SIDE }, flies: SIDE, text: rests, end: [`A_ChangeVelocity(${SIDE}, 0, 0, CVF_REPLACE)`, ...asks(["Rest"])], ways: ["ABC", "AC"], blind: true },
  { name: "glider", kind: "trail", own: "  +MISSILE\n", side: { A: FLOWN * SPEED, B: FLOWN * SPEED, C: (FLOWN + 1) * SPEED + SIDE }, text: flies(SPEED, 0), end: asks(["Rest", `A_Warp(AAPTR_DEFAULT, ${SIDE}, 0, 0, 0, WARPF_NOCHECKPOSITION | WARPF_ABSOLUTEOFFSET)`]), ways: ["ABC", "AC"], blind: true },
  { name: "lobbed", kind: "trail", own: "  +MISSILE\n", side: { A: FLOWN * SPEED, C: (FLOWN + FALLS) * SPEED }, text: flies(SPEED, LOFT, true), end: asks([...Array(FALLS).fill("Rest"), "A_SetAngle(90)"], ""), ways: ["AC"] },
  // [MGOOOOOO] And one that struck the floor, whose effects all stand there.
  { name: "struck", kind: "trail", own: "  +MISSILE\n", side: { A: STRUCK, B: STRUCK, C: STRUCK }, text: strikes, end: asks(Array(LYING).fill("Rest")), ways: ["ABC", "AC"], blind: true },
  { name: "round", kind: "barrel", own: "  var int user_lap;\n", text: round, end: ["A", 'A_SetUserVar("user_lap", user_lap + 1)', `A_JumpIf(user_lap < ${LAPS}, "Lap")`, "Stop"], ways: ["A".repeat(LAPS)] },
];
// [MGOOOOOO] Sends the actor that ran it to its Quiet label in the midst of its last timed frame, the label's name put after the others'.
export const SENDS = [(strings) => [PCD.DELAYDIRECT, CUT_AT, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, strings.push("Quiet") - 1, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE]];
export const buildWaysPk3 = () => buildFramesPk3(CASES, (c) => (c.text ?? lastText)(c), SENDS);

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config, CASES, `each client made the last effects of ${CASES.length * SPOTS} actors as the server ran them`);
// [MGOOOOOO] How late one may be whose message was lost, a few resends of it.
export const RESENT = 105;
export const CONFIGS = LAST_CONFIGS.filter((c) => ["snap3", "snap3ping100", "snap3ping100loss"].includes(c.name)).map((c) => (c.loss ? { ...c, when: RESENT } : c));
// [MGOOOOOO] And clients that often read an actor's last records at once.
CONFIGS.push({ ...CONFIGS[0], name: "snap3slow", stallUs: 50000 });
// [MGOOOOOO] And a link that loses each fifth tic's snapshots, so one of any tic of an end.
export const CUT_EVERY = 5;
CONFIGS.push({ ...CONFIGS[0], name: "snap3cuts", serverCvars: { ...CONFIGS[0].serverCvars, fua_snap_debug_cut: 1, fua_snap_debug_cutfrom: 1, fua_snap_debug_cutevery: CUT_EVERY } });

runScenarioIfMain(import.meta.url, () => ({ name: "netlastways", wad: buildWaysPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
