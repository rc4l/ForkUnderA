// [Doruk-Aksoy] The two-patch scenario: its patches, map and judges.
import test from "node:test";
import assert from "node:assert/strict";
import { RENAMING_PATCH, FRAME_PATCH, THING_CLASS, THING_SPRITE, buildPatchesMap, buildPatchesPk3, judgeThing, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehpatches.mjs";

test("one patch renames sprite 145 and the other uses it, each in its own DEHACKED lump", () => {
  assert.ok(RENAMING_PATCH.includes("145 = ZXSP") && !RENAMING_PATCH.includes("Frame"));
  assert.ok(FRAME_PATCH.includes("Sprite number = 145") && !FRAME_PATCH.includes("[SPRITES]"));
  const text = buildPatchesPk3().toString("latin1");
  assert.ok(text.includes("dehacked.deh") && text.includes("dehacked.txt") && text.includes(`sprites/${THING_SPRITE}0.lmp`));
  assert.ok(buildPatchesMap().things.some((t) => t.type === 20397));
});

test("judgeThing wants every copy on the renamed sprite", () => {
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: THING_SPRITE }], "x"), []);
  assert.equal(judgeThing([{ c: THING_CLASS, sprite: "SP00A" }], "x").length, 1);
  assert.deepEqual(judgeThing([], "x"), [`x: no ${THING_CLASS}`]);
});

const deps = (sprite) => ({ waitTics: async () => {}, rows: async () => [{ c: THING_CLASS, sprite }] });

test("judgeLaunch and judgeNetplay read every instance", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(THING_SPRITE))).failed, 0);
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps("SP00A"))).failed, 1);
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", deps(THING_SPRITE))).failed, 0);
});
