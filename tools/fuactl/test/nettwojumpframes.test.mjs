// [Kaori-Chani] Two jumps to one label: a tic apart, and each way an actor can go.
import test from "node:test";
import assert from "node:assert/strict";
import { CASES, CONFIGS, WAYS, buildTwoJumpFramesPk3, framesText }
  from "../scenarios/nettwojumpframes.mjs";

test("each case names its label twice by a server's jump, a frame of one tic after each", () => {
  assert.deepEqual(CASES.map((c) => c.kind), ["trail", "barrel", "monster"]);
  for (const c of CASES) {
    const text = framesText(c);
    assert.equal(text.match(/A_JumpIf\(random\(0, 1\) == 0, "Go"\)\n {4}TNT1 A 1\n/g).length, 2);
    assert.match(text, /MarkA"[^]*A_JumpIf[^]*MarkB"[^]*A_JumpIf[^]*Go:[^]*MarkC"/);
    assert.deepEqual(c.ways, WAYS);
  }
  assert.ok(buildTwoJumpFramesPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3threaded"]);
});
