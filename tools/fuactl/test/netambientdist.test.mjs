// [Kaori-Chani] The min/max ambient scenario: its two ambients and their sounds, the configs, and
// the judge of each client's listsoundchannels.
import test from "node:test";
import assert from "node:assert/strict";
import { THING } from "../src/doomnums.mjs";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { AMBIENTS, AMBIENT_TID, SOUND_SECONDS, PERIOD_SECONDS, SNDINFO, SCRIPTS, CONFIGS, MUTED,
  buildDistMap, buildDistPk3, playing, distFaults } from "../scenarios/netambientdist.mjs";

// [Kaori-Chani] The engine's rule, as ComputeAmbientDistances keeps it, to check the fixture by.
const distances = ([, , min, max, scale]) => {
  if ((min | max) === 0 || min > max) return null;
  const s = scale > 0 ? scale : 1;
  return [min * s, max * s];
};

test("both ambients select min and max distances, the one-shot's by its scale", () => {
  for (const a of AMBIENTS) assert.deepEqual(distances(a.args), a.distances, a.sound);
  assert.ok(AMBIENTS.some((a) => a.args[4] > 1), "one ambient scales its distances");
  assert.ok(AMBIENTS.some((a) => a.mode === "continuous"));
  assert.ok(AMBIENTS.some((a) => a.mode.startsWith("periodic")));
  assert.ok(PERIOD_SECONDS < SOUND_SECONDS, "a periodic copy plays until the next starts");
});

test("each sound has a lump and an $ambient line of its own", () => {
  for (const a of AMBIENTS) {
    assert.ok(SNDINFO.includes(`${a.sound} ${a.lump}\n`), a.sound);
    assert.ok(SNDINFO.includes(`$ambient ${a.index} ${a.sound} point ${a.mode} 1.0\n`), a.sound);
  }
  assert.equal(new Set(AMBIENTS.map((a) => a.lump)).size, AMBIENTS.length);
  const text = buildDistPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "sndinfo.txt", ...AMBIENTS.map((a) => `${a.lump}.wav`)])
    assert.ok(text.includes(name), name);
});

test("the ambients stand dormant on one tid, every start inside their max distance", () => {
  const things = buildDistMap().things;
  const ambients = things.filter((t) => t.type === THING.AmbientSound);
  assert.deepEqual(ambients.map((t) => [t.x, t.y, t.id, t.dormant,
    [t.arg0, t.arg1, t.arg2, t.arg3, t.arg4]]),
  AMBIENTS.map((a) => [...a.spot, AMBIENT_TID, true, a.args]));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 3);
  assert.equal(starts.length, 3);
  for (const a of AMBIENTS)
    for (const [cx, cy] of [[0, 0], [512, 0], [0, 512], [512, 512]])
      assert.ok(Math.hypot(cx - a.spot[0], cy - a.spot[1]) < a.distances[1], `${a.sound} corner`);
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type, s.code.at(-1)]),
    [[1, SCRIPT.CLOSED, PCD.TERMINATE]]);
});

test("listsoundchannels' lines count each ambient's sound, and nothing else's", () => {
  const text = [
    "zx/distloop at (256.00000, 0.00000, 256.00000), channel 4, flags 0x109, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "zx/distloop at (256.00000, 0.00000, 256.00000), channel 4+, flags 0x109, volume 1.00, "
      + "gain 0.0000, pitch 128, rate 1.000, sample 10",
    "zx/other at (0.00000, 0.00000, 0.00000), channel 4, flags 0x1, volume 1.00, gain 0.0000",
    "3 sounds playing",
  ].join("\n");
  const n = playing(text);
  assert.equal(n.get("zx/distloop"), 2);
  assert.equal(n.get("zx/distshot"), 0);
  assert.equal(n.size, AMBIENTS.length);
});

test("a client passes playing both, and fails each one it plays no copy of", () => {
  const both = new Map(AMBIENTS.map((a) => [a.sound, 1]));
  assert.deepEqual(distFaults("the player's client", both), []);
  assert.deepEqual(distFaults("the player's client", new Map([["zx/distloop", 1]])),
    ["the player's client plays no zx/distshot"]);
  assert.equal(distFaults("x", new Map()).length, AMBIENTS.length);
});

test("legacy and level 3, each with a player and an observer, muted", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  for (const c of CONFIGS) {
    assert.deepEqual([c.players, c.observers, c.clientCvars], [1, 1, MUTED]);
    assert.equal(c.serverCvars.fua_snap_nolegacy, c.name === "snap3" ? 3 : 0);
    assert.equal(c.serverCvars.fua_snap !== 0, c.name === "snap3");
  }
});
