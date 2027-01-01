// [rc4l] A clientside demo an observer recorded, played back: exit 0 when the running player it watched runs in the playback (zandronum@d04a70a98f3c), the intermission's countdown holds while the playback is paused (zandronum@1d9962b2229f), each shot of the runner's shows one flash in the playback as live, and a skip leaves no moves behind to catch up on (zandronum@c4b292277231).
//
// usage:  node scenarios/clientdemo.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acsScripts, PCD, SCRIPT, callSpecial } from "../src/acs.mjs";
import { readMenu } from "../src/ui.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows } from "../src/netacs.mjs";
import { lasting } from "./netgoneturns.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [rc4l] Where the observer's demo goes, beside no other run's.
export const DEMO = path.join(os.tmpdir(), "fuactl-clientdemo", `zxdemo-${process.pid}`).split(path.sep).join("/");
// [rc4l] Tics the runner runs while the observer records, and tics of the intermission recorded after.
export const RUN_TICS = 105, INTERMISSION_TICS = 280;
// [rc4l] How long the paused playback is watched for its countdown to move.
export const PAUSED_MS = 2500;
// [MGOOOOOO] Shots the runner fires, and the flash its class's Missile state makes for each on a client alone.
export const SHOTS = 3, FLASH = "ZxDemoFlash", RUNNER = "ZxDemoRunner";
export const DECORATE = `actor ${RUNNER} : DoomPlayer\n{\n  States\n  {\n  Missile:\n    PLAY E 6 A_SpawnItemEx("${FLASH}", 0, 0, 32, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)\n    PLAY E 6\n    Goto Spawn\n  }\n}\n${lasting(FLASH, true)}`;
export const MAPINFO = `gameinfo\n{\n  playerclasses = "${RUNNER}"\n}\n\nmap MAP01 "Run"\n{\n  next = "MAP02"\n}\n\nmap MAP02 "After"\n{\n}\n`;

// [rc4l] Two corridors apart, each long enough to run up for the whole recording, a player's and a deathmatch start in each since the observer plays too, and a closed script that ends the map.
export function buildClientDemoPk3() {
  const corridor = () => {
    const m = new UdmfMap();
    for (const [x, type] of [[0, 1], [512, 2]]) {
      m.room(x, -256, x + 256, 8192, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
      m.thing({ x: x + 128, y: 0, angle: 90, type });
      m.thing({ x: x + 128, y: 0, angle: 90, type: 11 });
    }
    return m;
  };
  const exit = [{ code: [...callSpecial(SPECIAL.Exit_Normal, [0]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 }];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", corridor(), { behavior: acsScripts(exit, []) })) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", corridor())) },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [rc4l] How far one player went across samples a tic or more apart, and their mean pace a tic, since a playback moves a watched player only every other tic.
export function travel(samples, player) {
  const at = samples.map((s) => ({ tic: s.tic, a: (s.actors || []).find((x) => x.player === player) })).filter((s) => s.a);
  let total = 0;
  for (let i = 1; i < at.length; i++) total += Math.hypot(at[i].a.x - at[i - 1].a.x, at[i].a.y - at[i - 1].a.y);
  const tics = at.length > 1 ? at[at.length - 1].tic - at[0].tic : 0;
  return { samples: at.length, total, pace: tics > 0 ? total / tics : 0 };
}

// [rc4l] Units a run of RUN_TICS covers at least, a third of a running player's 16 a tic.
export const RUN_UNITS = 560;

// [rc4l] What is wrong with the playback's level: the runner must be there and go the length of a run.
export function judgeTravel(r) {
  if (r.samples < 20) return [`the playback held the runner in only ${r.samples} samples`];
  if (!(r.total > RUN_UNITS)) return [`the runner went ${r.total.toFixed(1)} units in the playback`];
  return [];
}

// [rc4l] The seconds the intermission's board says are left, or null when it says none.
export function secondsLeft(lines) {
  const line = (lines || []).find((l) => /Entering .* in \d+ seconds?/.test(l.text));
  return line ? Number(/in (\d+) second/.exec(line.text)[1]) : null;
}

// [rc4l] What is wrong with the paused countdown: it must be shown, and read the same before and after.
export function judgeCountdown(before, after) {
  if (before === null || after === null) return ["the playback's intermission showed no countdown"];
  return before === after ? [] : [`the paused playback's countdown went from ${before} to ${after} seconds`];
}

// [rc4l] Each tic's player pawns on c until the level gives way to the intermission, or ms pass.
export async function sampleLevel(c, ms) {
  const samples = [];
  let last = -1;
  for (const until = Date.now() + ms; Date.now() < until; await cap.sleep(4)) {
    const t = await c.rpc("sim.tic").catch(() => ({}));
    if (samples.length && t.gamestate === cap.GS_INTERMISSION) break;
    const r = await c.rpc("world.actors", { players: true }).catch(() => null);
    if (r && r.tic !== last && (r.actors || []).length) { samples.push({ tic: r.tic, actors: r.actors }); last = r.tic; }
  }
  return samples;
}

// [rc4l] Records while the runner runs and the server ends the map, quits the recorder in the intermission to write the demo, and plays it back on an offline instance, since a disconnect sends a client to its Continue record.
export async function recordAndPlay(set, shots = 0) {
  const runner = set.clients.find((c) => c.role === "player");
  const recorder = set.clients.find((c) => c.role === "observer");
  await cap.exec(runner.c, "+forward");
  await cap.waitTics(set.server.c, RUN_TICS);
  await cap.exec(runner.c, "-forward").catch(() => {});
  for (let i = 0; i < shots; i++) {
    await cap.exec(runner.c, "+attack", { quietMs: 60 });
    await cap.waitTics(set.server.c, 4);
    await cap.exec(runner.c, "-attack", { quietMs: 60 });
    await cap.waitTics(set.server.c, 35);
  }
  const live = await flashesOn(recorder.c);
  await cap.exec(set.server.c, "puke 1");
  await cap.waitTics(set.server.c, INTERMISSION_TICS);
  await cap.exec(recorder.c, "quit").catch(() => {});
  recorder.c.close();
  recorder.c = null;
  const file = `${DEMO}.cld`;
  for (const until = Date.now() + 10000; !fs.existsSync(file) && Date.now() < until; ) await cap.sleep(100);
  if (!fs.existsSync(file)) return { runner, viewer: null, faults: [`the recorder wrote no demo at ${file}`] };
  const viewer = await addOffline(set, { cvars: VIEWER_CVARS });
  await cap.exec(viewer.c, `playdemo ${DEMO}`);
  await cap.waitInLevel(viewer.c);
  return { runner, viewer, live, faults: [] };
}

// [MGOOOOOO] The runner's flashes an instance holds, and the most it does until the level gives way to the intermission, or ms pass.
const flashesOn = async (c) => (await actorRows(c, { all: true })).filter((r) => r.c === FLASH).length;
async function flashesPlayed(c, ms) {
  let most = 0;
  for (const until = Date.now() + ms; Date.now() < until; await cap.sleep(50)) {
    if ((await c.rpc("sim.tic").catch(() => ({}))).gamestate === cap.GS_INTERMISSION) break;
    most = Math.max(most, await flashesOn(c));
  }
  return most;
}

// [MGOOOOOO] What is wrong with the flashes: one a shot, live and in the playback.
export const judgeFlashes = (live, played) => [["the recorder", live], ["the playback", played]].filter(([, n]) => n !== SHOTS).map(([what, n]) => `${what} showed ${n} flashes for ${SHOTS} shots, not ${SHOTS}`);

// [rc4l] Pauses the playback once its intermission shows the countdown, and reads it again PAUSED_MS later.
async function pausedCountdown(c) {
  let before = null;
  for (const until = Date.now() + 20000; before === null && Date.now() < until; await cap.sleep(200)) before = secondsLeft((await readMenu(c)).lines);
  if (before === null) return { before, after: null };
  await cap.exec(c, "demo_pause");
  before = secondsLeft((await readMenu(c)).lines);
  await cap.sleep(PAUSED_MS);
  return { before, after: secondsLeft((await readMenu(c)).lines) };
}

// [rc4l] Units a tic the runner may cover after a skip, past a runner's 16.7 and short of the double a backlog drained two a tic gives.
export const SKIP_PACE_MAX = 22;

// [rc4l] What is wrong with the runner's pace after a skip: they must run, at a runner's pace, not a backlog's.
export function judgeAfterSkip(r) {
  if (r.samples < 10) return [`the playback held the runner in only ${r.samples} samples after the skip`];
  if (!(r.pace > 4)) return [`the runner stood still after the skip, ${r.pace.toFixed(1)} units a tic`];
  return r.pace <= SKIP_PACE_MAX ? [] : [`the runner caught up on a backlog after the skip, ${r.pace.toFixed(1)} units a tic`];
}

// [rc4l] Skips tics of the playback mid-run in one go, then measures the runner's steps.
async function stepsAfterSkip(viewer, runner, tics) {
  await viewer.c.rpc("console.exec", { text: `demo_skiptics ${tics}` });
  return travel(await sampleLevel(viewer.c, 1200), runner.player);
}

export async function judgeNetplay(set, label, { config } = {}) {
  fs.mkdirSync(path.dirname(DEMO), { recursive: true });
  const { runner, viewer, live, faults } = await recordAndPlay(set, config?.shots);
  let facts = "";
  if (!faults.length && config?.skipTics) {
    const r = await stepsAfterSkip(viewer, runner, config.skipTics);
    faults.push(...judgeAfterSkip(r));
    facts = `after skipping ${config.skipTics} tics the runner went ${r.pace.toFixed(1)} units a tic`;
  } else if (!faults.length && config?.shots) {
    const played = await flashesPlayed(viewer.c, 30000);
    faults.push(...judgeFlashes(live, played));
    facts = `${config.shots} shots showed ${live} flashes live and ${played} in the playback`;
  } else if (!faults.length) {
    const r = travel(await sampleLevel(viewer.c, 30000), runner.player);
    const { before, after } = await pausedCountdown(viewer.c);
    faults.push(...judgeTravel(r), ...judgeCountdown(before, after));
    facts = `the runner went ${r.total.toFixed(0)} units, the paused countdown read ${before} then ${after}`;
  }
  try { fs.rmSync(`${DEMO}.cld`, { force: true }); } catch { /* ignore */ }
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")} (${facts})` : `PASS ${label}: ${facts}`], failed: faults.length ? 1 : 0 };
}

// [rc4l] The playback's viewer shows the intermission's countdown, which is off by default.
export const VIEWER_CVARS = { cl_intermissiontimer: 1 };
// [rc4l] A deathmatch, whose intermission's board counts down to the next map.
const RECORDED = { players: 1, observers: 1, serverCvars: { deathmatch: 1 }, clientCvars: { cl_run: 1 }, clientExtraArgs: [[], ["-record", DEMO]] };
export const CONFIGS = [{ name: "playback", ...RECORDED }, { name: "skip", ...RECORDED, skipTics: 35 },
  { name: "flash", ...RECORDED, shots: SHOTS }];

runScenarioIfMain(import.meta.url, () => ({ name: "clientdemo", wad: buildClientDemoPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
