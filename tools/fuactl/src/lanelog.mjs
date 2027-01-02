// [Doruk-Aksoy] Lanes of movers logged tic by tic from ACS and held to UZDoom's run of the same map: the script's rows, their reader and the comparison.
import { ACSF, callFunc, PCD } from "./acs.mjs";

export const FIX = 65536;
const KEYS = ["x", "y", "z", "angle", "vx", "vy", "vz"];
// [Doruk-Aksoy] Positions and speeds in map units, facings in degrees.
export const NEAR_ENOUGH = { x: 0.05, y: 0.05, z: 0.05, angle: 0.05, vx: 0.01, vy: 0.01, vz: 0.01 };

// [Doruk-Aksoy] A log line of numbers, each given as the words that push it, after string `tag` and parted by string `space`.
export function logNumbers(tag, space, reads) {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, tag, PCD.PRINTSTRING, ...reads.flatMap((words) => [...words, PCD.PRINTNUMBER, PCD.PUSHNUMBER, space, PCD.PRINTSTRING]), PCD.ENDLOG];
}

// [Doruk-Aksoy] Each tic, a line a lane: its number, the tic, the place, the facing and the velocity.
export function emitLaneRows(s, { tids, tics, tag = 0, space = 1 }) {
  for (let t = 0; t < tics; t++) {
    tids.forEach((id, i) => {
      const tid = [PCD.PUSHNUMBER, id];
      s.emit(...logNumbers(tag, space, [[PCD.PUSHNUMBER, i], [PCD.PUSHNUMBER, t], [...tid, PCD.GETACTORX], [...tid, PCD.GETACTORY], [...tid, PCD.GETACTORZ], [...tid, PCD.GETACTORANGLE],
        callFunc(ACSF.GetActorVelX, [id]), callFunc(ACSF.GetActorVelY, [id]), callFunc(ACSF.GetActorVelZ, [id])]));
    });
    s.emit(PCD.DELAYDIRECT, 1);
  }
}

// [Doruk-Aksoy] Every row of numbers a log has after a word.
export function readRows(log, word) {
  return [...String(log).matchAll(new RegExp(`${word} ((?:-?\\d+ ?)+)`, "g"))].map(([, row]) => row.trim().split(/\s+/).map(Number));
}

// [Doruk-Aksoy] A log's rows by lane and tic.
export function readLanes(log, word, count) {
  const lanes = Array.from({ length: count }, () => []);
  for (const [lane, tic, ...values] of readRows(log, word)) {
    if (!lanes[lane]) continue;
    const row = Object.fromEntries(KEYS.map((k, i) => [k, values[i] / FIX]));
    lanes[lane][tic] = { ...row, angle: (row.angle * 360 + 360) % 360 };
  }
  return lanes;
}

export const turnApart = (a, b) => Math.min(Math.abs(a - b), 360 - Math.abs(a - b));
const apart = (key, a, b) => (key === "angle" ? turnApart(a, b) : Math.abs(a - b));

// [Doruk-Aksoy] The first tic two runs of a lane part, theirs read `shift` tics on, since the engines run a map's scripts on either side of its things.
export function firstDifference(ours, theirs, shift = 0) {
  for (let t = 0; t < ours.length; t++) {
    const a = ours[t], b = theirs[t + shift];
    if (!a || !b) continue;
    const keys = KEYS.filter((k) => apart(k, a[k], b[k]) > NEAR_ENOUGH[k]);
    if (keys.length) return { tic: t, text: keys.map((k) => `${k} ${a[k].toFixed(3)} not ${b[k].toFixed(3)}`).join(", ") };
  }
  return null;
}

// [Doruk-Aksoy] What parts two runs of every lane but those ours alone gets right, by the one shift that fits most; a lane with `until` is compared that many tics.
export function compareLanes(lanes, ours, theirs, tics) {
  const compared = lanes.map((lane, i) => ({ lane, i })).filter(({ lane }) => !lane.oursOnly);
  if (compared.some(({ i }) => theirs[i].filter(Boolean).length !== tics)) return ["UZDoom did not log every lane"];
  const shifts = [0, 1, -1].map((shift) => compared.map(({ lane, i }) => ({ lane, d: firstDifference(ours[i].slice(0, lane.until), theirs[i], shift) })).filter(({ d }) => d));
  const best = shifts.reduce((a, b) => (b.length < a.length ? b : a));
  return best.map(({ lane, d }) => `${lane.name}: parts from UZDoom at tic ${d.tic}, ${d.text}`);
}
