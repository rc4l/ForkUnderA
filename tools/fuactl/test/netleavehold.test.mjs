// [Kaori-Chani] The leave-hold scenario: its map and script, and the judges of the server's leaves
// and of where a machine last drew the player at each.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { START_X, START_Y, STEP, EVERY, LEAVES, TOLERANCE, CONFIGS, LEAVE_COMMAND, stepScript,
  buildLeaveHoldMap, buildLeaveHoldPk3, moverIn, finalsOf, lastsOf, leaveFaults, drawnFaults,
  judgeNetplay, untilSampled } from "../scenarios/netleavehold.mjs";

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
  assert.deepEqual(code.slice(-2), [PCD.GOTO, 8]);
  assert.ok(EVERY <= SERIES_TICS, "a step within the series' tics sends no teleport");
  assert.ok((STEP < 32 * EVERY) && (STEP > 4 * TOLERANCE));
});

test("a machine's player is its mirror where the snapshot draws, else its own row", () => {
  const legacy = { player: 0, x: 1 };
  const mirror = { player: 0, x: 2, mirror: 1 };
  assert.equal(moverIn([{ player: 1, x: 9 }, legacy, mirror], 0, true), mirror);
  assert.equal(moverIn([legacy], 0, true), null);
  assert.equal(moverIn([legacy], 0, false), legacy);
  assert.equal(moverIn(undefined, 0, false), null);
});

test("the server's finals are its last x while playing before each leave", () => {
  const s = (x, playing) => ({ x, playing });
  assert.deepEqual(finalsOf([s(10, true), s(30, true), s(30, false), s(30, false), s(128, true),
    s(148, true), s(null, false), s(168, true), s(168, false)]), [30, 148, 168]);
  assert.deepEqual(finalsOf([s(null, true), s(5, false)]), []);
  assert.deepEqual(leaveFaults([1, 2, 3, 4]), []);
  assert.match(leaveFaults([1, 2])[0], /left 2 times, not 4/);
});

test("a machine's lasts are its x before each time it stopped drawing the player", () => {
  assert.deepEqual(lastsOf([null, 10, 12, null, null, 128, 140, null]), [12, 140]);
  assert.deepEqual(lastsOf([5, 6]), []);
});

test("a last drawn x over a unit from where the player left fails, as a cut glide would", () => {
  assert.deepEqual(drawnFaults([30, 148], [30, 147.5]), []);
  assert.deepEqual(drawnFaults([30, 148, 168], [25, 148 - TOLERANCE, 155]),
    ["last drew the player 5.0, 13.0 units from where it left, in 2 of 3 leaves"]);
  assert.deepEqual(drawnFaults([30, 148], [30]),
    ["stopped drawing the player 1 times for 2 leaves"]);
});

test("legacy is the control and level 3 the judged config, each with an observer", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS[0].serverCvars, LEGACY_SERVER_CVARS);
  assert.deepEqual(CONFIGS[1].serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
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

// [Kaori-Chani] A set whose server plays player 0 until the leave command and again at its join,
// stepping it each answer, and whose bridge rejects every call, those in flight too, once closed.
function fakeSet(join = (w) => { w.playing = true; return { joined: true }; }) {
  const w = { playing: true, tic: 0, x: START_X, closed: false, execs: [], joins: 0, inflight: 0 };
  const rpc = async (method) => {
    w.inflight++;
    await turns(3);
    w.inflight--;
    if (w.closed) throw new Error("bridge closed");
    if (method === "net.state")
      return { clients: [{ player: 0, state: "spawned", spectating: !w.playing }] };
    w.tic++;
    if (w.playing) w.x += STEP;
    return { tic: w.tic, actors: [{ player: 0, x: w.x }] };
  };
  const server = { role: "server", c: { rpc } };
  const mover = { role: "player", player: 0, c: { rpc } };
  const calls = {
    exec: async (c, text) => {
      w.execs.push([(c === server.c) ? "server" : "client", text]);
      if (text === `${LEAVE_COMMAND} 0`) w.playing = false;
    },
    sleep: (ms) => turns((ms > 100) ? 40 : 2),
    waitTics: () => turns(40),
    joinGame: async () => { w.joins++; return join(w); },
  };
  const observer = { role: "observer", player: 1, c: { rpc } };
  return { set: { server, clients: [mover, observer] }, calls, w };
}

test("each leave is the server's command, the mover sending only its joins", async () => {
  const { set, calls, w } = fakeSet();
  const r = await judgeNetplay(set, "MAP01 legacy", { config: CONFIGS[0], calls });
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(w.execs, Array(LEAVES).fill(["server", `${LEAVE_COMMAND} 0`]));
  assert.equal(w.joins, LEAVES);
  assert.ok(1 + w.joins <= COMMAND_CAP, "the set's own join and the lane's");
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
  await assert.rejects(judgeNetplay(set, "MAP01 legacy", { config: CONFIGS[0], calls }),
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
    await assert.rejects(judgeNetplay(set, "MAP01 snap3", { config: CONFIGS[1], calls }),
      /joinGame threw/);
    await turns(20);
  } finally {
    process.off("unhandledRejection", seen);
  }
  assert.deepEqual(unhandled, []);
});

test("a read the bridge drops mid-lane fails the lane with its reason", async () => {
  const { set, calls } = fakeSet((w) => { w.closed = true; return { joined: true }; });
  await assert.rejects(judgeNetplay(set, "MAP01 snap3", { config: CONFIGS[1], calls }),
    /bridge closed/);
});
