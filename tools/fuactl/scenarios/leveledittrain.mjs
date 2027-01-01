// [Doruk-Aksoy] A train of three cars moved by ACS along a loop of map spots (features/level-edit, the compiler's lib/fua_path.bcs), by fixtures/leveledit/train: exit 0 when it stops exactly at each station, speeds up and slows down evenly between them, never fails to fit, the player and the passengers stand still in their cars all the way, the view on board steps with the car, no surface is drawn under a subsector's number that is no longer its own, and it goes on after a save.
//
// usage:  node scenarios/leveledittrain.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import * as cap from "../src/capture.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { pausedFrames, PICTURE_TOLERANCE } from "./manymovers.mjs";
import { ROUTE, trainPk3 } from "../fixtures/leveledit/train.mjs";

export const STOPS = ROUTE.map(([x, y, wait], i) => ({ x, y, wait, i })).filter((r) => r.wait > 0);
const MOST = 14, GAIN = 0.125, SEAT = [-10, 8];

const NUMBER = "(-?\\d+(?:\\.\\d+)?(?:e-?\\d+)?)";
const TRAIN = new RegExp(`TRAIN stops (\\d+) at (-?\\d+) speed ${NUMBER} refused (\\d+) length ${NUMBER} car ${NUMBER} ${NUMBER} ${NUMBER}`);

// [Doruk-Aksoy] What one TrainWhere said, null when it said nothing.
export function parseTrain(text) {
  const t = TRAIN.exec(String(text ?? ""));
  if (!t) return null;
  const [stops, station, speed, refused, length, x, y, angle] = t.slice(1).map(Number);
  const riders = [...String(text).matchAll(new RegExp(`TRAIN rider (\\d+) car (\\d+) ${NUMBER} ${NUMBER} ${NUMBER}`, "g"))].map((m) => m.slice(1).map(Number)).map(([tid, car, u, v, z]) => ({ tid, car, u, v, z }));
  return { stops, station, speed, refused, length, x, y, angle, riders };
}

// [Doruk-Aksoy] What is wrong with the readings of one round: stands are those taken at stops, the first being where everyone should still stand, runs those between.
export function judgeRide(stands, runs) {
  const faults = [];
  const [first] = stands;
  for (const s of stands) {
    const stop = STOPS.find((r) => r.i === s.station);
    if (!stop || Math.hypot(s.x - stop.x, s.y - stop.y) > 0.05) faults.push(`it stood ${stop ? Math.hypot(s.x - stop.x, s.y - stop.y).toFixed(3) : "nowhere near"} from stop ${s.station}`);
    if (s.speed !== 0) faults.push(`it stood at stop ${s.station} at a speed of ${s.speed}`);
  }
  if (new Set(stands.map((s) => s.station)).size !== STOPS.length) faults.push(`it stood at stops ${stands.map((s) => s.station).join(" ")}`);
  const speeds = runs.map((r) => r.speed), fastest = Math.max(0, ...speeds);
  if (Math.abs(fastest - MOST) > 0.01) faults.push(`its fastest was ${fastest}, not ${MOST}`);
  for (const r of [...stands, ...runs]) {
    if (r.refused) { faults.push(`${r.refused} moves did not fit`); break; }
  }
  // [Doruk-Aksoy] By a wall that turns a body shifts a little, so a unit or two is no slip.
  for (const was of first?.riders ?? []) {
    const far = Math.max(...[...stands, ...runs].map((r) => { const now = r.riders.find((p) => p.tid === was.tid); return now && now.car === was.car ? Math.hypot(now.u - was.u, now.v - was.v, now.z - was.z) : Infinity; }));
    if (!(far <= 2)) faults.push(`${was.tid ? `passenger ${was.tid}` : "the player"} went ${far === Infinity ? "out of their car" : `${far.toFixed(1)} units through it`}`);
  }
  if (!first?.riders.some((p) => p.tid === 0) || first.riders.length < 5) faults.push(`${first?.riders.length ?? 0} riders were seen`);
  return faults;
}

// [Doruk-Aksoy] How far the view got from the places the car stood at, tic by tic: on board it steps with the car, so between two frames it moves by a whole tic's way, up to BEND less for a seat off the middle in a bend, or not at all.
const BEND = 1;
export function judgeView(csv) {
  const [head, ...rows] = csv.trim().split(/\r?\n/).map((l) => l.split(","));
  const x = head.indexOf("x"), y = head.indexOf("y");
  if (x < 0 || y < 0) return [`the view trace has no x and y in ${head.join(" ")}`];
  const steps = rows.slice(1).map((r, i) => Math.hypot(r[x] - rows[i][x], r[y] - rows[i][y]));
  const part = steps.filter((d) => d > 0.05 && d < MOST - BEND).length, whole = steps.filter((d) => d >= MOST - BEND).length;
  if (whole < 5) return [`the view moved a tic's way in only ${whole} of ${steps.length} frames`];
  return part ? [`the view moved part of a tic's way in ${part} frames, ${whole} times all of it`] : [];
}

// [Doruk-Aksoy] Surfaces drawn for a frame or more under the number of a subsector that had gone to another place, so they were missing or lit as that place is.
const LATE = "gpu/late_links", RELINKED = "levelmesh/repaint_link";
export const mostOf = (text, name) => parseConsoleJson(text).find((r) => r.name === name)?.max ?? 0;
export function judgeLinks(relinked, late) {
  if (!relinked) return ["no surface got another subsector's number, so nothing was tried"];
  return late ? [`${late} surfaces of one frame were drawn under a subsector's number that was no longer theirs`] : [];
}

// [Doruk-Aksoy] Cars whose walls and floors only went along, with nothing of them baked again, as a full bake draws them where they are.
export function judgePictures(pauses) {
  return pauses.filter((p) => p.diff === null || !(p.diff <= PICTURE_TOLERANCE)).map((p) => (p.diff === null ? `no picture ${p.name}` : `the picture ${p.name} differs from a baked one by ${p.diff.toFixed(1)} in a block`));
}

const SAVE = "fuactl_leveledittrain.zds";
export async function judgeLaunch(c, inst, label) {
  const faults = [], stands = [], runs = [];
  const where = async () => parseTrain(await cap.exec(c, "pukename TrainWhere 1", { quietMs: 250, maxMs: 6000, until: /TRAIN rider 0 .*/ }));
  const until = async (want, tics) => {
    for (let t = 0; t < tics; t += 8) {
      const now = await where();
      if (now && want(now)) return now;
      if (now && now.speed > 0) runs.push(now);
      await cap.waitTics(c, 8);
    }
    throw new Error("the train never got there");
  };
  await cap.waitTics(c, 30);
  await cap.exec(c, `pukename TrainBoard 1 ${SEAT.join(" ")}`);
  await cap.waitTics(c, 10);
  stands.push(await where());
  const links = { relinked: 0, late: 0 };
  let viewed = false;
  const outDir = tempDir("leveledittrain-"), pauses = [];
  const picture = async (key, name) => {
    await cap.exec(c, "cl_capfps 1");
    pauses.push(await pausedFrames(c, { key, name, holds: () => true }, 0, outDir));
    await cap.exec(c, "cl_capfps 0");
  };
  for (let leg = 1; leg <= STOPS.length; leg++) {
    if (!viewed) {
      await until((s) => s.speed >= MOST - 0.001 && Math.abs(s.y - ROUTE[0][1]) < 0.01, 1500);
      const file = path.join(os.tmpdir(), `fua_train_${process.pid}.csv`).replace(/\\/g, "/");
      await cap.exec(c, `fua_viewtrace 160 ${file}`, { quietMs: 1500, maxMs: 8000, until: /every frame written/ });
      if (fs.existsSync(file)) { faults.push(...judgeView(fs.readFileSync(file, "utf8"))); fs.unlinkSync(file); } else faults.push("no view trace");
      // [Doruk-Aksoy] Each reading holds the last 240 frames alone.
      for (let n = 0; n < 8; n++) {
        links.relinked = Math.max(links.relinked, mostOf(await cap.exec(c, `fua_stats json ${RELINKED}`, cap.SLOW_COMMAND), RELINKED));
        links.late = Math.max(links.late, mostOf(await cap.exec(c, `fua_stats json ${LATE}`, cap.SLOW_COMMAND), LATE));
        await cap.waitTics(c, 12);
      }
      viewed = true;
    }
    if (leg === 2) {
      await until((s) => s.speed > MOST / 2, 1500);
      await cap.exec(c, `save ${SAVE}`, { quietMs: 500 });
      await cap.waitTics(c, 10);
      await cap.exec(c, `load ${SAVE}`, { quietMs: 500 });
      await cap.waitInLevel(c);
      await cap.waitTics(c, 10);
    }
    if (leg === STOPS.length) {
      // [Doruk-Aksoy] Down the length of the car from its end, with no message over it.
      for (const line of ["con_notifytime 0", "pukename TrainLook 0 6", "pukename TrainCamera 1 -100 4 56"]) await cap.exec(c, line);
      const bent = (s) => Math.abs(s.angle * 4 - Math.round(s.angle * 4));
      await until((s) => s.speed > MOST / 2 && bent(s) > 0.2, 1500);
      await picture("bend", "in a bend");
      await until((s) => s.speed > MOST / 4 && bent(s) < 0.002, 1500);
      await picture("straight", "on a straight");
    }
    stands.push(await until((s) => s.stops === leg + 1 && s.speed === 0, 2500));
  }
  faults.push(...judgePictures(pauses), ...judgeLinks(links.relinked, links.late), ...judgeRide(stands, runs));
  const check = await cap.exec(c, "fua_leveledit_check", { quietMs: 1500 });
  if (!/LEVELEDIT CHECK open 0 bent 0 partners 0 alone 0 links 0 areas 0/.test(check)) faults.push(`the nodes are off: ${/LEVELEDIT CHECK.*/.exec(check)?.[0]}`);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the train went round its ${stands[0].length.toFixed(0)} units through ${STOPS.length} stations, standing exactly at each, with ${stands[0].riders.length} aboard who stayed where they stood, drawn within ${Math.max(...pauses.map((p) => p.diff)).toFixed(1)} of a full bake on the move`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "leveledittrain", wad: trainPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
