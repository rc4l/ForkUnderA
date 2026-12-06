// [MGOOOOOO] DECORATE and ACS pieces for a scenario whose actors count themselves in for each event they must reach and out as they reach it, through closed scripts 2 and 3, so its counter cvar ends at 0 only if every actor and every check did right.
import { acsScripts, addToCVar, callFunc, AcsScript, ACSF, PCD } from "./acs.mjs";

// [MGOOOOOO] The p-codes these checks need beyond acs.mjs's, numbered as in p_acs.h.
export const PCD_MORE = { SUBTRACT: 15, NE: 20, GT: 22, DECSCRIPTVAR: 49 };

export const IN = "ACS_ExecuteAlways(2, 0)";
export const OUT = "ACS_ExecuteAlways(3, 0)";
export const STAY = "    BAL1 A -1\n    Stop";
// [MGOOOOOO] Where a reached or a forbidden event leaves the actor, drawn as frames B and E so a trace of its sprite tells them from flying.
const STAY_REACHED = "    BAL1 B -1\n    Stop";
const STAY_FORBIDDEN = "    BAL1 E -1\n    Stop";

// [MGOOOOOO] Spawn counts the actor in once for each event it must reach, so none can stand in for another, then runs action (if any) and goes to Fly.
export const spawn = (need, action = null) =>
  `  Spawn:\n${Array.from({ length: need }, (_, i) => `    BAL1 A 0 ${i ? "" : "NoDelay "}${IN}`).join("\n")}\n${action ? `    BAL1 A 0 ${action}\n` : ""}    Goto Fly`;
// [MGOOOOOO] Fly checks cond each tic and goes to label once it holds; with no cond it just flies.
export const fly = (cond, label) => (cond ? `  Fly:\n    BAL1 A 1 A_JumpIf(${cond}, "${label}")\n    Loop` : `  Fly:\n${STAY}`);
// [MGOOOOOO] A required event: counts the actor out once, then goes on to next, or stays there.
export const reached = (label, next = null) => `  ${label}:\n    BAL1 B 0 ${OUT}\n${next ? `    Goto ${next}` : STAY_REACHED}`;
// [MGOOOOOO] A forbidden event: counts the actor in again, so the map cannot end at 0.
export const forbidden = (label) => `  ${label}:\n    BAL1 E 0 ${IN}\n${STAY_FORBIDDEN}`;
// [MGOOOOOO] A required event decided by cond on entering label, else nothing counted, and it goes on to next (or stays).
export const when = (label, cond, next = null) =>
  `  ${label}:\n    BAL1 A 0 A_JumpIf(${cond}, "${label}Ok")\n${next ? `    Goto ${next}` : STAY}\n${reached(`${label}Ok`, next)}`;
// [MGOOOOOO] A state that waits each tic until cond holds, then counts the actor out once.
export const waits = (label, cond) => `  ${label}:\n    BAL1 A 1 A_JumpIf(${cond}, "${label}Done")\n    Loop\n${reached(`${label}Done`)}`;

// [MGOOOOOO] The words reading an actor's x, y, z or angle, and the difference of two actors' x, y or z.
export const actorX = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORX];
export const actorY = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORY];
export const actorZ = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORZ];
export const actorAngle = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORANGLE];
const READS = [PCD.GETACTORX, PCD.GETACTORY, PCD.GETACTORZ];
const minus = (a, b, read) => [PCD.PUSHNUMBER, a, read, PCD.PUSHNUMBER, b, read, PCD_MORE.SUBTRACT];
export const apartX = (a, b) => minus(a, b, PCD.GETACTORX);
export const apartZ = (a, b) => minus(a, b, PCD.GETACTORZ);

const OP = { "==": PCD.EQ, "!=": PCD_MORE.NE, "<": PCD.LT, ">": PCD_MORE.GT };

// [MGOOOOOO] The words leaving an actor's handle by its tid, 0 for the script's activator.
export const handleOf = (tid) => callFunc(ACSF.fua_GetActorHandle, [tid]);

// [MGOOOOOO] Script steps run after a map's spawns: a { delay }, words to { run }, a check counted in and out again when { words } op want holds, or within { near } of want,
// [MGOOOOOO] or { hold: [a, b, tics] }, counted out when a's place less b's stays what it first was (or { against } x, y and z words) for that many tics; the n-th check that fails sets bit n of strings[1]'s cvar.
export function scriptChecks(steps) {
  return (at) => {
    const s = new AcsScript();
    let n = 0;
    steps.forEach((st, k) => {
      if (st.delay) return void s.emit(PCD.DELAYDIRECT, st.delay);
      if (st.run) return void s.emit(...st.run);
      s.emit(...addToCVar(0, 1));
      if (st.near) {
        s.emit(...st.words, PCD.PUSHNUMBER, st.want, PCD_MORE.SUBTRACT, PCD.ASSIGNSCRIPTVAR, 4);
        s.emit(PCD.PUSHSCRIPTVAR, 4, PCD.PUSHNUMBER, st.near, PCD.LT).jump(PCD.IFNOTGOTO, `no${k}`);
        s.emit(PCD.PUSHSCRIPTVAR, 4, PCD.PUSHNUMBER, -st.near, PCD_MORE.GT).jump(PCD.IFNOTGOTO, `no${k}`);
      } else if (st.hold) {
        // [MGOOOOOO] Against the words of { against } each tic when given (an offset the engine keeps), else against the first tic's difference.
        const [a, b, tics] = st.hold;
        if (!st.against) READS.forEach((read, v) => s.emit(...minus(a, b, read), PCD.ASSIGNSCRIPTVAR, v));
        s.emit(PCD.PUSHNUMBER, tics, PCD.ASSIGNSCRIPTVAR, 3).label(`loop${k}`).emit(PCD.DELAYDIRECT, 1);
        READS.forEach((read, v) => s.emit(...minus(a, b, read), ...(st.against ? st.against[v] : [PCD.PUSHSCRIPTVAR, v]), PCD_MORE.NE).jump(PCD.IFGOTO, `no${k}`));
        s.emit(PCD_MORE.DECSCRIPTVAR, 3, PCD.PUSHSCRIPTVAR, 3).jump(PCD.IFGOTO, `loop${k}`);
      } else s.emit(...st.words, PCD.PUSHNUMBER, st.want, OP[st.op]).jump(PCD.IFNOTGOTO, `no${k}`);
      s.emit(...addToCVar(0, -1)).jump(PCD.GOTO, `done${k}`).label(`no${k}`).emit(...addToCVar(1, 2 ** (n++ % 31))).label(`done${k}`);
    });
    return s.words(at);
  };
}

// [MGOOOOOO] The checks a failures cvar's value names, by their order among a script's checks (0 the first).
export function failedChecks(value) {
  return Array.from({ length: 31 }, (_, n) => n).filter((n) => (value >> n) & 1);
}

// [MGOOOOOO] The map's scripts: 1 (puked once the level is up) runs before, spawns each [class, ...] at spots spotTid.. with tids actorTid.., then runs after (or the words after(strings) gives for where they start); 2 and 3 add to and take from the counter, strings[0], and strings[1] is the failures cvar.
export function countedBehavior({ counter, failures, spawn: spawns, before = [], after = [], strings: extra = [], spotTid, actorTid }) {
  const strings = [counter, failures, ...spawns.map(([cls]) => cls), ...extra];
  const code = spawns.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [2 + i, spotTid + i, actorTid + i, 0]), PCD.DROP]);
  const head = [...before, ...code];
  const tail = typeof after === "function" ? after(strings)(head.length) : after;
  return acsScripts([
    { code: [...head, ...tail, PCD.TERMINATE], open: false, number: 1 },
    { code: [...addToCVar(0, 1), PCD.TERMINATE], open: false, number: 2 },
    { code: [...addToCVar(0, -1), PCD.TERMINATE], open: false, number: 3 },
  ], strings);
}
