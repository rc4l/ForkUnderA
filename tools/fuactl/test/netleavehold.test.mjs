// [Kaori-Chani] The leave-hold scenario: its map and script, and the judges of the server's leaves
// and of where a machine last drew the player at each.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD } from "../src/acs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { START_X, START_Y, STEP, EVERY, LEAVES, TOLERANCE, CONFIGS, LEAVE_COMMAND, stepScript,
  buildLeaveHoldMap, buildLeaveHoldPk3, leaveHeldAt, leaveEnds, waysText, leaveFaults, drawnFaults,
  judgeNetplay, untilSampled, runFaults, RUN, RUN_SCRIPT, RUN_TICS }
  from "../scenarios/netleavehold.mjs";

// [Kaori-Chani] teleport_compute.h's SNAP_TELEPORT_SERIES_TICS, within which a script's move
// glides.
const SERIES_TICS = 4;

test("the player starts on its lane, the observer's start off it", () => {
  const things = buildLeaveHoldMap().things;
  assert.deepEqual(things.filter((t) => t.type === 1).map((t) => [t.x, t.y]), [[START_X, START_Y]]);
  assert.ok(things.some((t) => (t.type === 2) && (t.y !== START_Y)));
  assert.ok(buildLeaveHoldPk3().toString("latin1").includes("maps/MAP01.wad"));
});

test("the script steps the player STEP east every EVERY tics, a series that glides", () => {
  const code = stepScript();
  assert.ok(code.every((w) => Number.isInteger(w)), "every word is a number");
  assert.deepEqual(code.slice(0, 2), [PCD.DELAYDIRECT, EVERY]);
  const set = code.indexOf(PCD.SETACTORPOSITION);
  assert.ok(code.slice(0, set).includes(STEP * 65536) && code.slice(0, set).includes(PCD.ADD));
  const run = code.indexOf(PCD.IFGOTO) + 1, back = code.indexOf(PCD.GOTO, set);
  assert.equal(code[back + 1], 8);
  assert.equal(code[run], 8 + 4 * (back + 2), "the run comes after the steps");
  assert.deepEqual(code.slice(-2), [PCD.GOTO, code[run]]);
  assert.equal(code.filter((w) => w === ACSF.SetActorVelocity).length, 2 * RUN_TICS);
  assert.ok(START_X + RUN * (RUN_TICS + 11) < 2048 && RUN > 4 * TOLERANCE);
  assert.ok(EVERY <= SERIES_TICS, "a step within the series' tics sends no teleport");
  assert.ok((STEP < 32 * EVERY) && (STEP > 4 * TOLERANCE));
});

// [Kaori-Chani] A server bridge answering the leave's four calls at the given tics, the player
// stepped 20 a tic and playing until the leave, which `takes` or not.
function leaveBridge(tics, takes = true) {
  let n = 0;
  let playing = true;
  return { rpc: async (method) => {
    const tic = tics[n++];
    if (method === "console.exec") {
      playing = !takes;
      return { executed: true };
    }
    if (method === "net.state")
      return { gametic: tic, clients: [{ player: 0, state: "spawned", spectating: !playing }] };
    return { tic, actors: [{ player: 0, x: 100 + 20 * tic, vx: 3, netid: 1 }] };
  } };
}

test("a leave's x and id are the server's in its own pass, a step short of none", async () => {
  assert.deepEqual(await leaveHeldAt(leaveBridge([7, 7, 7, 7]), 0), { x: 240, v: 3, id: 1 });
  assert.equal(await leaveHeldAt(leaveBridge([7, 8, 8, 8]), 0), null);
  assert.equal(await leaveHeldAt(leaveBridge([7, 7, 8, 8]), 0), null);
  assert.equal(await leaveHeldAt(leaveBridge([7, 7, 7, 8]), 0), null);
  assert.equal(await leaveHeldAt(leaveBridge([7, 7, 7, 7], false), 0), null);
});

test("fewer leaves than LEAVES fail the fixture, as does one whose reads a tic split", () => {
  assert.deepEqual(leaveFaults([1, 2, 3, 4]), []);
  assert.match(leaveFaults([1, 2])[0], /left 2 times, not 4/);
  assert.match(leaveFaults([1, null, 3, null])[0], /around 2 of 4 leaves/);
});

// [Kaori-Chani] An observer's log as ghostactor.cpp prints it: two leaves of id 1, a hold landing
// and a first look never held, around another id's end, a drop and a reset, in CRLF.
const LEAVE_LOG = [
  "leavelog: id 1 leaves at tic 400: newest x 548.00 at tic 398, renderMS 11000, posAheadMS 0, "
    + "sampled x 548.00, offset -0.40 (owed 0.40), drawn x 547.20: held",
  "leavelog: id 9 hold ends (the cap) at tic 401 after 2 frames, last drawn x 12.00",
  "leavelog: id 1 hold ends (landed) at tic 402 after 3 frames, last drawn x 548.00",
  "[snap] events: 0 applied",
  "leavelog: id 1 leaves at tic 600: newest x 708.00 at tic 598, renderMS 1, posAheadMS 0, "
    + "sampled x 708.00, offset 0.00 (owed 0.00), drawn x 706.60: never held",
  "leavelog: id 1 leaves in a reset at tic 700: present 0, drawn x 800.00, newest x 800.00 at "
    + "tic 699",
  "leavelog: id 1 dropped, its class changed at tic 800: present 1, drawn x -3.50, newest x 0.00 "
    + "at tic 0 (no record)",
].join("\r\n");

test("the leave log's ends are a hold's end, a leave never held and a drop, an id's alone", () => {
  assert.deepEqual(leaveEnds(LEAVE_LOG, new Set([1])), [
    { way: "landed", x: 548 }, { way: "never held", x: 706.6 },
    { way: "leaves in a reset", x: 800 }, { way: "dropped, its class changed", x: -3.5 }]);
  assert.deepEqual(leaveEnds(LEAVE_LOG, new Set([9])), [{ way: "the cap", x: 12 }]);
  assert.deepEqual(leaveEnds(LEAVE_LOG, new Set([2])), []);
  assert.deepEqual(leaveEnds(undefined, new Set([1])), []);
  assert.equal(waysText(leaveEnds(LEAVE_LOG, new Set([1, 9]))),
    "the cap 1, landed 1, never held 1, leaves in a reset 1, dropped, its class changed 1");
  assert.equal(waysText([]), "none");
});

test("a logged end over a unit from where the player left fails, naming its way", () => {
  const landed = (x) => ({ way: "landed", x });
  assert.deepEqual(drawnFaults([30, 148], [landed(30), landed(147.5)]), []);
  assert.deepEqual(drawnFaults([30, 148, 168],
    [{ way: "never held", x: 25 }, landed(148 - TOLERANCE), { way: "the cap", x: 155 }]),
  ["last drew the player 5.0 (never held), 13.0 (the cap) units from where it left, in 2 of 3 "
    + "leaves"]);
  assert.deepEqual(drawnFaults([30, 148], [landed(30)]),
    ["its leave log ended the player's mirror 1 times for 2 leaves"]);
});

test("level 3 is the judged config, with an observer", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, !!c.runs]),
    [["snap3", false], ["snap3running", true]]);
  for (const c of CONFIGS)
    assert.deepEqual(c.serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
  assert.ok(CONFIGS.every((c) => (c.players === 1) && (c.observers === 1)));
  assert.equal(LEAVES, 4);
});

// [Kaori-Chani] sv_limitcommands' joins and spectates a client may send in 60 seconds (sv_main.h).
const COMMAND_CAP = 8;

// [Kaori-Chani] n turns of the event loop, which the fake set's calls take in place of time.
const turns = (n) => new Promise((resolve) => {
  let k = n;
  const go = () => ((--k > 0) ? setImmediate(go) : resolve());
  setImmediate(go);
});

// [Kaori-Chani] A set whose bridge answers the calls waiting at each tic in the order sent, as the
// engine's does, rejecting all once closed, its server stepping player 0 each tic it plays.
function fakeSet(join = (w) => { w.playing = true; return { joined: true }; }, { short = 0 } = {}) {
  const w = { playing: true, tic: 0, x: START_X, closed: false, execs: [], joins: 0,
    inflight: 0, waiting: [], leavelog: false,
    log: "leavelog: id 1 hold ends (landed) at tic 0 after 1 frames, last drawn x 0.00\r\n" };
  // [Kaori-Chani] Once its leave log is on, the observer logs each leave's hold landing `short` of
  // where the server last stepped the player, with another id's end.
  const logLeave = () => {
    const at = (x) => `at tic ${w.tic + 2} after 3 frames, last drawn x ${x.toFixed(2)}\r\n`;
    if (w.leavelog)
      w.log += `leavelog: id 5 hold ends (the cap) ${at(0)}leavelog: id 1 hold ends (landed) `
        + at(w.x - short);
  };
  const answer = (who, method, args) => {
    if (method === "net.state") {
      return { gametic: w.tic,
        clients: [{ player: 0, state: "spawned", spectating: !w.playing }] };
    }
    if (method === "console.exec") {
      w.execs.push([who, args.text]);
      if ((who === "observer") && (args.text === "fua_csnap_leavelog 1")) w.leavelog = true;
      if (args.text === `${LEAVE_COMMAND} 0`) {
        w.playing = false;
        logLeave();
      }
      return { executed: true };
    }
    return { tic: w.tic, actors: [{ player: 0, x: w.x, netid: 1 }] };
  };
  const tic = () => {
    w.tic++;
    if (w.playing) w.x += STEP;
    for (const c of w.waiting.splice(0)) c.resolve(answer(c.who, c.method, c.args));
  };
  const rpcOf = (who) => async (method, args = {}) => {
    w.inflight++;
    if (w.waiting.length === 0) turns(3).then(tic);
    const reply = await new Promise((resolve) => w.waiting.push({ who, method, args, resolve }));
    w.inflight--;
    if (w.closed) throw new Error("bridge closed");
    return reply;
  };
  const server = { role: "server", c: { rpc: rpcOf("server") } };
  const mover = { role: "player", player: 0, c: { rpc: rpcOf("client") } };
  const calls = {
    sleep: (ms) => turns((ms > 100) ? 40 : 2),
    waitTics: () => turns(40),
    joinGame: async () => { w.joins++; return join(w); },
    readLog: (m) => ((m.role === "observer") ? w.log : ""),
  };
  const observer = { role: "observer", player: 1, c: { rpc: rpcOf("observer") } };
  return { set: { server, clients: [mover, observer] }, calls, w };
}

test("each leave is the server's command, the mover sending only its joins", async () => {
  const { set, calls, w } = fakeSet();
  const r = await judgeNetplay(set, "MAP01 snap3", { calls });
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(w.execs.filter(([who]) => who !== "observer"),
    Array(LEAVES).fill(["server", `${LEAVE_COMMAND} 0`]));
  assert.equal(w.joins, LEAVES);
  assert.ok(1 + w.joins <= COMMAND_CAP, "the set's own join and the lane's");
});

test("a run is puked before the first leave, and one who stands then tests nothing", async () => {
  assert.deepEqual(runFaults([{ v: RUN }, { v: -RUN }]), []);
  assert.match(runFaults([{ v: RUN }, { v: 0 }, null])[0], /wasn't running at 2 of 3 leaves, so/);
  const { set, calls, w } = fakeSet();
  const r = await judgeNetplay(set, "MAP01 snap3running", { calls, config: { runs: true } });
  assert.deepEqual(w.execs[1], ["server", `puke ${RUN_SCRIPT}`]);
  assert.match(r.line, /wasn't running at 4 of 4 leaves/);
});

test("a spectate between the server's read of x and its read of play loses no step", async () => {
  const { set, calls, w } = fakeSet();
  const r = await judgeNetplay(set, "MAP01 snap3", { calls });
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(w.execs, [["observer", "fua_csnap_leavelog 1"],
    ...Array(LEAVES).fill(["server", `${LEAVE_COMMAND} 0`])]);
  assert.match(r.line, /its leave log's ends: .* landed 4$/);
  assert.ok(w.x > START_X + LEAVES * STEP, "the player stepped between leaves");
});

// [Kaori-Chani] The level-3 judge's line on a fake set whose observer logs each landing `short`.
async function judgedShort(short, readLog = null) {
  const { set, calls } = fakeSet(undefined, { short });
  if (readLog) calls.readLog = readLog;
  return judgeNetplay(set, "MAP01 snap3", { calls });
}

test("the observer's leave log judges where each leave last drew the player", async () => {
  const short = await judgedShort(1.4);
  assert.equal(short.failed, 1);
  assert.match(short.line, /: last drew the player 1\.4 \(landed\), 1\.4 .* in 4 of 4 leaves$/);
  assert.equal((await judgedShort(TOLERANCE)).failed, 0);
  assert.match((await judgedShort(0, () => "")).line,
    /ended the player's mirror 0 times for 4 leaves$/);
});

test("a leave waits for a sample with the player playing, and a join for one without", async () => {
  const out = [];
  const pending = untilSampled(out, true, () => turns(1), 1000);
  out.push({ x: 1, playing: false });
  await turns(3);
  out.push({ x: 2, playing: true });
  assert.equal(await pending, true);
  assert.equal(await untilSampled(out, true, () => turns(1), 0), true);
  const ended = Object.assign([{ x: 2, playing: true }], { ended: true });
  assert.equal(await untilSampled(ended, false, () => turns(1), 1000), false);
  let t = 0;
  await assert.rejects(untilSampled(out, false, () => turns(1), 10, () => (t += 4)),
    /never sampled the player out/);
});

test("a join that never takes fails the lane, naming the leave", async () => {
  const { set, calls } = fakeSet(() => ({ joined: false }));
  await assert.rejects(judgeNetplay(set, "MAP01 snap3", { calls }),
    /player's client never joined again after leave 1/);
});

test("a throw mid-lane fails that lane alone, its reads' rejections handled", async () => {
  const unhandled = [];
  const seen = (e) => unhandled.push(e);
  process.on("unhandledRejection", seen);
  try {
    const { set, calls } = fakeSet(async (w) => {
      while (w.inflight === 0) await turns(1);
      w.closed = true;
      throw new Error("joinGame threw");
    });
    await assert.rejects(judgeNetplay(set, "MAP01 snap3", { calls }),
      /joinGame threw/);
    await turns(20);
  } finally {
    process.off("unhandledRejection", seen);
  }
  assert.deepEqual(unhandled, []);
});

test("a read the bridge drops mid-lane fails the lane with its reason", async () => {
  const { set, calls } = fakeSet((w) => { w.closed = true; return { joined: true }; });
  await assert.rejects(judgeNetplay(set, "MAP01 snap3", { calls }),
    /bridge closed/);
});
