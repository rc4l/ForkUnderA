// [Kaori-Chani] A player a script runs at 40 units a tic, then drops from high enough to fall
// faster still, as an observer's screen shows them: exit 0 when their steps are spread over each
// tic's frames, as legacy draws them, as at level 3 a step past 32 units was drawn at once, 35 a
// second. And run into the far wall and back, they must never be drawn in it.
//
// usage:  node scenarios/netfastplayer.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, repliesEachTic } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { drawnFigures, drawnText, MILD_JITTER_MS, nameByNumber, numberFaults, PLAYER_TID }
  from "./netpawnfollow.mjs";

// [Kaori-Chani] The run's units a tic, its length, and the height the fall starts from, over 110
// tics up; and SNAP_SLIDE_SNAP_UNITS, which both must pass.
export const SPEED = 40, RUN_TICS = 90, DROP_Z = 7000, FAR_STEP = 32;
export const LENGTH = 5120, CEILING = 8192, X = 192, START_Y = 64, FALL_Y = 2048;
export const RUN_SCRIPT = 2, DROP_SCRIPT = 3, READS = 35;
// [Kaori-Chani] The share of the server's steps that must be far ones, the frames a tic that can
// tell a slide from a jump, and the share of the screen's quarter tics it may stand still for.
export const FAR_SHARE = 0.75, MIN_RATE = 3, MAX_STILL = 0.25;
// [Kaori-Chani] Each stage: its script, the tics till its reads, and how far along a place is.
export const STAGES = [
  { name: "running", script: RUN_SCRIPT, lead: 6, along: (p) => p.y },
  { name: "falling", script: DROP_SCRIPT, lead: 40, along: (p) => -p.z },
];

// [Kaori-Chani] The stage at the wall: how far short of it they start, [units a tic, tics] each
// way and the rounds, and how far past where the server can have them a frame may have them.
export const WALL_SCRIPT = 4, WALL_FROM = 160, WALL_RUNS = [[SPEED, 6], [-SPEED, 5]];
export const WALL_ROUNDS = 8, WALL_LEAD = 6, WALL_SLACK = 1.5, WALL_Y = LENGTH - 16;

const num = (v) => [PCD.PUSHNUMBER, v];

// [Kaori-Chani] SetActorVelocity(player, 0, SPEED, 0, false, false) each tic for RUN_TICS; and
// SetActorPosition(player, X, FALL_Y, DROP_Z, false).
const speedFor = (speed, tics) => Array.from({ length: tics }, () => [
  ...callFunc(ACSF.SetActorVelocity, [PLAYER_TID, 0, speed * 65536, 0, 0, 0]), PCD.DROP,
  PCD.DELAYDIRECT, 1]).flat();
const putAt = (y, z) => [...num(PLAYER_TID), ...num(X * 65536), ...num(y * 65536),
  ...num(z * 65536), ...num(0), PCD.SETACTORPOSITION, PCD.DROP];
export const runCode = () => [...speedFor(SPEED, RUN_TICS), PCD.TERMINATE];
export const dropCode = () => [...putAt(FALL_Y, DROP_Z), PCD.TERMINATE];
export const wallCode = () => [...putAt(LENGTH - WALL_FROM, 0),
  ...Array.from({ length: WALL_ROUNDS }, () =>
    WALL_RUNS.flatMap(([speed, tics]) => speedFor(speed, tics))).flat(), PCD.TERMINATE];

export function buildFastPlayerPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, LENGTH, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: X, y: START_Y, angle: 90, type: 1 });
  m.thing({ x: 384, y: FALL_Y, angle: 180, type: 2 });
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: RUN_SCRIPT, type: SCRIPT.CLOSED, code: runCode() },
    { number: DROP_SCRIPT, type: SCRIPT.CLOSED, code: dropCode() },
    { number: WALL_SCRIPT, type: SCRIPT.CLOSED, code: wallCode() }];
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, []) })) }]);
}

// [Kaori-Chani] How far along the player's own actor, never its mirror, was on each tic read.
export function placesOf(reads, player, along) {
  return reads.flatMap(({ tic, ms, replies: [reply] }) => {
    const pawn = (reply?.actors || []).find((r) => r.player === player && !r.mirror);
    return pawn ? [{ tic, ms, y: along(pawn) }] : [];
  });
}

// [Kaori-Chani] What is wrong with a stage: on the server, too few far steps to test one; on the
// screen, too few frames to tell, or a player who stands between steps.
export function stageFaults(server, observer, frames, figures) {
  const bad = (f) => [`${f}, so the fixture is invalid`];
  if (server.length < READS / 2 || observer.length < READS / 2)
    return bad(`it was read on ${server.length} and ${observer.length} tics`);
  const steps = server.slice(1).map((p, i) => (p.y - server[i].y) / (p.tic - server[i].tic));
  const far = steps.filter((s) => s > FAR_STEP).length;
  if (far < steps.length * FAR_SHARE)
    return bad(`only ${far} of the server's ${steps.length} steps passed ${FAR_STEP} units`);
  const rate = (frames.length - 1) / (frames.at(-1)?.t - frames[0]?.t);
  if (!(rate >= MIN_RATE) || figures.steps === 0)
    return bad(`the screen drew ${rate.toFixed(1)} frames a tic, not ${MIN_RATE}`);
  return (figures.still > figures.steps * MAX_STILL)
    ? [`the screen stood still for ${figures.still} of ${figures.steps} quarter tics`] : [];
}

// [Kaori-Chani] What is wrong at the wall: the server's player never against it, or never back, or
// a frame that drew them in it.
export function wallFaults(server, frames) {
  const bad = (f) => [`${f}, so the fixture is invalid`];
  const ys = server.map((p) => p.y), most = Math.max(...ys);
  if (!(most >= WALL_Y - 1) || !(Math.min(...ys) < WALL_Y - SPEED))
    return bad(`the server's player went from ${Math.min(...ys).toFixed(1)} to ${most.toFixed(1)}`);
  if (frames.length < READS * MIN_RATE) return bad(`the screen drew ${frames.length} frames`);
  const past = frames.filter((f) => f.y > WALL_Y + WALL_SLACK);
  return past.length ? [`${past.length} of ${frames.length} frames drew them in the wall, up to `
    + `${(Math.max(...past.map((f) => f.y)) - WALL_Y).toFixed(1)} units`] : [];
}

export async function judgeNetplay(set, label, _run, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, readEachTic = repliesEachTic,
    takeShown = (c, who) => c.rpc("player.shown", { player: who }) } = deps;
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player").player;
  const observer = set.clients.find((m) => m.role === "observer");
  const faults = numberFaults({ player }), lines = [];
  const stage = async ({ script, lead, along }) => {
    await waitTics(sc, READS);
    await exec(sc, `puke ${script}`, { quietMs: 40 });
    await waitTics(sc, lead);
    // [Kaori-Chani] The first take starts the frames being kept, the second has the stage's.
    await takeShown(observer.c, player);
    const [server, drawn] = (await Promise.all([sc, observer.c].map((c) =>
      readEachTic(c, READS, [["world.actors", { players: true, mirrors: true }]]))))
      .map((reads) => placesOf(reads, player, along));
    const { frames } = await takeShown(observer.c, player);
    return { server, drawn, rows: frames.map((f) => ({ t: f.t, y: along(f) })) };
  };
  for (const s of STAGES) {
    const { name } = s;
    const { server, drawn, rows } = await stage(s);
    const figures = drawnFigures(rows, server, drawn);
    faults.push(...stageFaults(server, drawn, rows, figures).map((f) => `${name}, ${f}`));
    lines.push(`${name} ${drawnText(figures)}`);
  }
  const wall = await stage({ script: WALL_SCRIPT, lead: WALL_LEAD, along: (p) => p.y });
  faults.push(...wallFaults(wall.server, wall.rows).map((f) => `at the wall, ${f}`));
  const most = Math.max(...wall.rows.map((f) => f.y)) - WALL_Y;
  lines.push(`at the wall ${most.toFixed(2)} units past where the server can have them at most`);
  const r = result(label, faults, `a player past ${FAR_STEP} units a tic slides on the screen`);
  return { ...r, line: `${r.line}; ${lines.join("; ")}` };
}

// [Kaori-Chani] Legacy, which slides a step of any length, is the control; and at 144 frames a
// second, four to a tic, a jump and a slide can be told apart.
export const RATE = 144;
const seats = { players: 1, observers: 1, clientCvars: { vid_maxfps: RATE, vid_vsync: 0 } };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [["legacy", LEGACY_SERVER_CVARS], ["level2", LEVEL2_SNAP_CVARS], ["snap3", level3]]
  .flatMap(([name, serverCvars]) => [{ name, ...seats, serverCvars },
    { name: `${name}mild`, ...seats, jitter: `0,${MILD_JITTER_MS}`, serverCvars }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netfastplayer", wad: buildFastPlayerPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
