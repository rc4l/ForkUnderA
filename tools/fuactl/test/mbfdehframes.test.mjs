// [Doruk-Aksoy] The DSDHacked frames scenario: its patch and map, and its judges of the thing's frame, the flash and a save's reload.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, FLASH_FRAMES, THING_CLASS, THING_SPRITE, buildDehFramesMap, buildDehFramesPk3, flashFrame, judgeFlashes, judgeThing, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehframes.mjs";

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

test("judgeThing reads the patched thing's sprite", () => {
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: THING_SPRITE }], "x"), []);
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: "TNT1A" }], "x"), [`x: ${THING_CLASS} draws TNT1A, not ${THING_SPRITE}`]);
  assert.deepEqual(judgeThing([], "x"), [`x: no ${THING_CLASS}`]);
});

// [Doruk-Aksoy] A fake engine whose flash alternates over the patched frames and whose thing draws `sprite`.
function fake({ sprite = THING_SPRITE, saved = true } = {}) {
  let n = 0;
  return { waitTics: async () => {}, sleep: async () => {}, waitInLevel: async () => {}, exists: () => saved, savePath: "x.zds",
    rows: async () => [{ c: THING_CLASS, sprite }],
    exec: async (c, text) => (text === "fua_dev_dehframes" ? `dehframes weapon 1 flash ${FLASH_FRAMES[n++ % 2]}` : "") };
}

test("judgeLaunch passes the thing, the flash and the reload, and names a failure", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, fake())).failed, 0);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", {}, fake({ saved: false }))).line, /no save was written/);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", {}, fake({ sprite: "TNT1A" }))).line, /after the reload/);
});

test("judgeNetplay judges the server's thing and the player's flash", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake())).failed, 0);
  assert.equal((await judgeNetplay({ ...set, clients: [] }, "MAP01 lan", fake({ sprite: "TNT1A" }))).failed, 1);
});
