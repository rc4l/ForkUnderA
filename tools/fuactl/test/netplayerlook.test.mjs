import { test } from "node:test";
import assert from "node:assert/strict";
import { CLASS, SLOTS, FRAMES, LOOK_TICS, CONFIGS, decorate, buildScripts, buildPlayerLookPk3, judgeLooks } from "../scenarios/netplayerlook.mjs";

const looks = (frames, turned = false) => Array.from({ length: LOOK_TICS / 2 }, (_, i) => ({ frame: frames[i % frames.length], turned }));

test("the configs are the snapshot at level 2 on a LAN and level 3 at 100 ms, each with an observer", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag, c.serverCvars.fua_snap_nolegacy]),
    [["snap2", 1, 1, undefined, 2], ["snap3ping100", 1, 1, "100,100", 3]]);
});

// [MGOOOOOO] The shared states must sit past the six parents a record's depth names, and the kept picture be set in no time, or the scenario tests what always worked.
test("the class shares its pose and its keeping states with a class 101 parents up", () => {
  const text = decorate();
  assert.equal(SLOTS, 100);
  assert.match(text, /actor ZxSharedLook : DoomPlayer[^]*ZxPose:\s+PLAY G 4\s+PLAY H 4\s+Loop\s+ZxKeep:\s+"----" A 4\s+"----" B 4\s+Loop/);
  assert.match(text, /ZxHurt:\s+PLAY E 0\s+Goto ZxKeep/);
  assert.match(text, /actor ZxSlot1 : ZxSharedLook \{\}\n/);
  assert.match(text, /actor ZxSlot100 : ZxSlot99 \{\}\n/);
  assert.match(text, new RegExp(`actor ${CLASS} : ZxSlot100`));
  assert.equal(text.split("ZxPose:").length, 2);
});

test("five scripts a player's client may run, and a pack that builds", () => {
  assert.deepEqual(buildScripts().map((s) => s.number), [1, 2, 3, 4, 5]);
  assert.ok(buildPlayerLookPk3().length > 0);
});

test("the pose, the kept picture and the rest pass, upright and turned over", () => {
  assert.deepEqual(judgeLooks(looks("GH"), FRAMES.pose, false), []);
  assert.deepEqual(judgeLooks(looks("E", true), FRAMES.kept, true), []);
  assert.deepEqual(judgeLooks(looks("A"), FRAMES.rest, false), []);
});

test("an idle body in place of the pose, half the pose, and a pose that stays fail", () => {
  assert.deepEqual(judgeLooks(looks("A"), FRAMES.pose, false), ["drew frames A, not GH"]);
  assert.deepEqual(judgeLooks(looks("G"), FRAMES.pose, false), ["drew frames G, not GH"]);
  assert.deepEqual(judgeLooks(looks("AE"), FRAMES.rest, false), ["drew frames AE, not A"]);
});

test("an upright body on the ceiling and a turned one on the floor fail, and so do too few looks", () => {
  assert.deepEqual(judgeLooks(looks("GH"), FRAMES.pose, true), ["drew it upright in 40 of 40 looks"]);
  assert.deepEqual(judgeLooks(looks("A", true), FRAMES.rest, false), ["drew it turned over in 40 of 40 looks"]);
  assert.deepEqual(judgeLooks([{ frame: "G", turned: false }], FRAMES.pose, false), ["drew the player in only 1 looks"]);
});
