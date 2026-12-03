// [Doruk-Aksoy] The DSDHacked frames scenario: its patch and map, and its judges of the thing's frame, the flash and a save's reload.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { DEHACKED, DEATH_SCRIPT, DEATH_SPRITE, THING_TID, FLASH_FRAMES, THING_CLASS, THING_SPRITE, buildDehFramesMap, buildDehFramesPk3, flashFrame, judgeFlashes, judgeThing, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehframes.mjs";

test("the patch puts a thing on frame 20000 and the plasma flash on 20010 and 20011", () => {
  for (const s of ["Initial frame = 20000", "Frame 20000", "Frame 20010", "Frame 20011", "Weapon 5", "Firing frame = 20010"]) assert.ok(DEHACKED.includes(s), s);
  assert.ok(buildDehFramesMap().things.some((t) => t.type === 20397));
  assert.ok(buildDehFramesPk3().toString("latin1").includes("dehacked.txt"));
});

test("flashFrame reads the dev tool's flash frame", () => {
  assert.equal(flashFrame("dehframes weapon 79 flash 20011"), 20011);
  assert.equal(flashFrame("dehframes weapon 79 flash none"), null);
  assert.equal(flashFrame(""), null);
});

test("judgeFlashes wants both patched frames and nothing else", () => {
  assert.deepEqual(judgeFlashes([20010, 20011, 20010]), []);
  assert.deepEqual(judgeFlashes([20010, 20010]), ["the plasma flash never reached frame 20011"]);
  assert.deepEqual(judgeFlashes([20010, 20011, -1]), ["the plasma flash showed frames -1"]);
});

test("judgeThing reads every copy of the patched thing", () => {
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: THING_SPRITE }], "x"), []);
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: "TNT1A" }], "x"), [`x: ${THING_CLASS} draws TNT1A, not ${THING_SPRITE}`]);
  assert.deepEqual(judgeThing([], "x"), [`x: no ${THING_CLASS}`]);
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: DEATH_SPRITE }, { c: THING_CLASS, sprite: THING_SPRITE, mirror: 1 }], "y", DEATH_SPRITE),
    [`y: the mirror of ${THING_CLASS} draws ${THING_SPRITE}, not ${DEATH_SPRITE}`]);
});

test("the death script sets the thing's Death state", () => {
  assert.deepEqual(DEATH_SCRIPT.slice(0, 2), [PCD.PUSHNUMBER, THING_TID]);
  assert.ok(DEATH_SCRIPT.includes(334));
  assert.ok(DEHACKED.includes("Death frame = 20001"));
});

// [Doruk-Aksoy] A fake engine whose flash alternates over the patched frames and whose thing draws `sprite`, then `dead` once puked.
function fake({ sprite = THING_SPRITE, dead = DEATH_SPRITE, saved = true } = {}) {
  let n = 0, puked = false;
  return { waitTics: async () => {}, sleep: async () => {}, waitInLevel: async () => {}, exists: () => saved, savePath: "x.zds",
    rows: async () => [{ c: THING_CLASS, sprite: puked ? dead : sprite }],
    exec: async (c, text) => {
      if (text === "puke 1") puked = true;
      return text === "fua_dev_dehframes" ? `dehframes weapon 1 flash ${FLASH_FRAMES[n++ % 2]}` : "";
    } };
}

test("judgeLaunch passes the thing, the flash and the reload, and names a failure", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, fake())).failed, 0);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", {}, fake({ saved: false }))).line, /no save was written/);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", {}, fake({ sprite: "TNT1A" }))).line, /after the reload/);
});

test("judgeNetplay judges the server's thing, the player's flash and every client's Death frame", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 legacy", fake())).failed, 0);
  assert.equal((await judgeNetplay(set, "MAP01 legacy", fake({ dead: THING_SPRITE }))).failed, 1);
  assert.equal((await judgeNetplay({ ...set, clients: [] }, "MAP01 legacy", fake({ sprite: "TNT1A" }))).failed, 1);
  // [Doruk-Aksoy] With snapshots only the server is held to the Death frame, the record not naming an unowned frame yet.
  const base = fake();
  const snap = { ...base, config: { name: "snap" }, rows: async (c, o) => (c === "p" ? [{ c: THING_CLASS, sprite: THING_SPRITE }] : base.rows(c, o)) };
  const r = await judgeNetplay(set, "MAP01 snap", snap);
  assert.equal(r.failed, 0);
  assert.match(r.line, /the server took the script's Death frame/);
});
