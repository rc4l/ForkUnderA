// [MGOOOOOO] netlastdraws' and netdeathonce's worlds: every group has a jump and the server's own count of each effect, and one kill leaves a body that isn't gibbed.
import test from "node:test";
import assert from "node:assert/strict";
import { COUNT, CUT_AT, DECORATE, GROUPS, STAY, buildDrawsPk3, effectsAt, groupFaults, CONFIGS } from "../scenarios/netlastdraws.mjs";
import { buildOncePk3, CONFIGS as ONCE, LATER, SOON } from "../scenarios/netdeathonce.mjs";

test("each group jumps, and counts each effect on the server as on a client", () => {
  for (const g of GROUPS) {
    const text = g.fade.join("\n");
    assert.match(text, /A_Jump(\(128|IfInventory)/, g.name);
    assert.equal(text.split("ZxDrawSaid").length, text.split("ZxDrawMark").length, g.name);
    assert.ok(DECORATE.includes(`Actor ${g.cls} `));
  }
  const [ahead, behind, ...loops] = GROUPS, held = loops.pop();
  assert.ok(ahead.after === CUT_AT && CUT_AT < STAY, "gone before its jump");
  assert.ok(behind.told && behind.after === undefined);
  assert.ok(loops.length === 3 && loops.every((g) => g.after > STAY && g.fade.at(-1) === "Loop"));
  assert.ok(loops[2].fade.some((f) => /^BAL1 C 1 A_Jump/.test(f)), "a jump on a frame with a stay");
  assert.ok(held.fade.some((f) => f.includes("A_JumpIfInventory")) && held.fade[0].includes("A_GiveInventory"));
  assert.ok(buildDrawsPk3().toString("latin1").includes("ZxDrawTaker"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.stallUs]), [["snap3", undefined], ["snap3slow", 50000]]);
});

test("a client's effects are held against the server's place by place", () => {
  const server = effectsAt([{ c: "ZxDrawMark", x: 60, y: 256 }, { c: "ZxDrawMark", x: 100, y: 296 }, { c: "other", x: 60, y: 256 }, { c: "ZxDrawMark", x: 60, y: 456 }], "ZxDrawMark", 0);
  assert.equal(server.length, COUNT);
  assert.deepEqual([server[0], server[26], server.reduce((a, b) => a + b, 0)], [1, 1, 2]);
  assert.deepEqual(groupFaults(server, server), []);
  assert.deepEqual(groupFaults(effectsAt([], "ZxDrawMark", 0), server), [`2 of ${COUNT} made too few`]);
  assert.deepEqual(groupFaults(server.map((n) => n + 1), server), [`${COUNT} of ${COUNT} made too many`]);
});

test("a view leaves a dead player before and after its death has grown old", () => {
  assert.ok(SOON < LATER && LATER > 17 && LATER < 35);
  assert.deepEqual(ONCE.map((c) => c.name), ["snap3", "level2"]);
  assert.ok(buildOncePk3().toString("latin1").includes("PLAY N -1"));
});
