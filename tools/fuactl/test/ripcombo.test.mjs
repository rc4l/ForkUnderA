import { test } from "node:test";
import assert from "node:assert/strict";
import { MAPS, CONFIGS, ONLINE_ONLY, SIDES, judgeCopies, buildRipComboPk3, behavior, REST_UNITS } from "../scenarios/ripcombo.mjs";
import { snapLevel } from "../scenarios/netburrow.mjs";

const row = (c, x, extra = {}) => ({ c, x, y: 256, z: 24, health: 1000, sprite: "BAL1E", alpha: 1, player: -1, ...extra });

test("the configs are legacy, the snapshot at levels 2 and 3, and legacy at 100 ms of ping, offline played plain and through a savegame", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, snapLevel(c)]), [["legacy", 0], ["snap", 2], ["snap3", 3], ["ping100", 0]]);
  assert.deepEqual(SIDES.map((s) => s.name), ["plain", "saved"]);
});

// [MGOOOOOO] The joined map has nothing to join offline, and every other one saves at a tic of its own.
test("only the joined map is online only, and every offline map saves mid-way", () => {
  assert.deepEqual(ONLINE_ONLY, ["MAP07"]);
  for (const [map, m] of Object.entries(MAPS)) if (!m.online) assert.ok(m.saveAt > 0 && m.saveAt < (m.settle ?? 120), `${map} saves at ${m.saveAt}`);
});

test("a client's copy is judged by place, offset from its host, health, frame and alpha", () => {
  const server = [row("RCStickySpent", 580, { sprite: "BAL1B" }), row("RCWalkerSpent", 600, { health: 995 }), row("RCStickyOnce", 580, { alpha: 0.5, sprite: "BAL2B" }),
    row("RCWalkerTier", 600), row("RCBox", 300, { health: 995 })];
  assert.deepEqual(judgeCopies("MAP04", server, server), []);
  const client = server.map((a) => (a.c === "RCStickyOnce" ? { ...a, sprite: "BAL1B", x: a.x + REST_UNITS + 1 } : a.c === "RCWalkerSpent" ? { ...a, health: 1000 } : a));
  assert.deepEqual(judgeCopies("MAP04", server, client), [
    "its RCStickyOnce rests at (583.0, 256.0, 24.0), 3.0 from the server's",
    "its RCStickyOnce sits 3.0 off the server's offset from its RCWalkerTier",
    "its RCStickyOnce shows BAL1B where the server's shows BAL2B",
    "its RCWalkerSpent has 1000 health where the server's has 995",
  ]);
  assert.deepEqual(judgeCopies("MAP01", [row("RCRipper", 1080, { alpha: 0.5 }), row("RCBox", 300)], [row("RCBox", 300)]), ["holds no RCRipper"]);
  assert.deepEqual(judgeCopies("MAP01", [], []), ["the server holds no RCRipper", "the server holds no RCBox"]);
  assert.deepEqual(judgeCopies("MAP01", [row("RCRipper", 1080, { alpha: 0.5 }), row("RCBox", 300)], [row("RCRipper", 1080), row("RCBox", 300)]),
    ["its RCRipper is at alpha 1 where the server's is at 0.5"]);
  // [MGOOOOOO] A joiner's frame is left out, as it holds none of the user variables set before it came.
  assert.deepEqual(judgeCopies("MAP07", [row("RCDrillSlow", 1080, { sprite: "BAL2E" }), row("RCBoxWest", 300), row("RCBox", 592)],
    [row("RCDrillSlow", 1080), row("RCBoxWest", 300), row("RCBox", 592)], { frames: false }), []);
});

test("each map's rules pass its outcome and name what differs from it", () => {
  const ok = [row("RCBox", 300, { health: 980 }), row("RCRipper", 1080, { alpha: 0.5, sprite: "BAL2E" })];
  assert.deepEqual(MAPS.MAP01.judge(ok), []);
  assert.deepEqual(MAPS.MAP01.judge([row("RCBox", 300), row("RCRipper", 900, { sprite: "BAL1A" })]), [
    "its RCBox has 1000 health, not ripped 1 to 8 times", "its RCRipper shows BAL1A at (900.0, 256.0, 24.0), not exploded",
    "its RCRipper is at alpha 1, not 0.5 (its Rip state never entered)"]);
  assert.deepEqual(MAPS.MAP09.judge([row("RCDrillRipEast", 1084), row("RCDrillShootWest", 4, { health: 50, sprite: "BAL1B" })]), []);
  assert.deepEqual(MAPS.MAP09.judge([row("RCDrillRipEast", 1084, { alpha: 0.5 }), row("RCDrillShootWest", 4, { health: 45, sprite: "BAL1E" })]), [
    "its RCDrillShootWest has 45 health, not 50", "its RCDrillShootWest shows BAL1E, not stuck", "its RCDrillRipEast is at alpha 0.5, not 1 (a Rip state entered)"]);
  const walked = (c, x, y, extra) => ({ ...row(c, x, extra), y });
  assert.deepEqual(MAPS.MAP04.judge([walked("RCBox", 300, 128, { health: 995 }), walked("RCWalkerTier", 600, 190, { health: 995 }), walked("RCWalkerSpent", 600, 446, { health: 995 }),
    walked("RCStickyOnce", 580, 190, { sprite: "BAL2B", alpha: 0.5 }), walked("RCStickySpent", 580, 446, { sprite: "BAL1B" })]), []);
  assert.deepEqual(MAPS.MAP08.judge([row("RCMine", 490, { health: 10, sprite: "BAL1A" }), { ...row("DoomPlayer", 512), player: 0 }, row("RCBox", 300, { health: 990 }),
    row("RCPlayerRipper", 4)]), []);
  assert.deepEqual(MAPS.MAP08.judge([]), ["holds no RCMine", "holds no RCMine", "holds no RCBox", "holds no RCPlayerRipper"]);
});

test("the pk3 holds every map, and a later spawn waits its tics on its own spot", () => {
  const data = buildRipComboPk3();
  assert.equal(data.readUInt32LE(0), 0x04034b50);
  for (const map of Object.keys(MAPS)) assert.ok(data.includes(Buffer.from(`maps/${map}.wad`)), map);
  assert.ok(behavior("MAP08").length > behavior("MAP01").length);
});
