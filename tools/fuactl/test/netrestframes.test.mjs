// [Doruk-Aksoy] Last frames that end in a one-tic frame: each kind with a jump and without, and the links it runs on.
import test from "node:test";
import assert from "node:assert/strict";
import { decorateOf } from "../scenarios/netlastframes.mjs";
import { CASES, CONFIGS, JUMPS, KINDS, buildRestFramesPk3, framesText }
  from "../scenarios/netrestframes.mjs";

const QUICK = CASES.filter((c) => c.name.endsWith(" quick"));
const REST = CASES.filter((c) => !QUICK.includes(c));

test("each kind has its jumping lanes and one without a jump", () => {
  for (const kind of KINDS) {
    const own = REST.filter((c) => c.kind === kind);
    assert.equal(own.filter((c) => c.ways.length === 2).length, JUMPS);
    assert.deepEqual(own.filter((c) => c.ways.length === 1).map((c) => c.name), [`${kind} plain`]);
  }
});

// [Kaori-Chani] Each kind's jumps always, only the barrel's by a jump no client can draw.
test("a quick lane of each kind shows a one-tic frame between instant ones after its jump", () => {
  assert.deepEqual(QUICK.map((c) => c.kind), KINDS);
  for (const c of QUICK) {
    const text = framesText(c);
    assert.match(text, /Go:\n[^:]*MarkB[^:]*    BAL1 E 1\n[^:]*MarkC[^:]*    Stop\n/, c.name);
    assert.ok(text.includes(c.clean ? "A_JumpIf(health <= 0" : "A_Jump(256"), c.name);
  }
  assert.deepEqual(QUICK.filter((c) => c.clean).map((c) => c.kind), ["barrel"]);
});

test("a one-tic frame comes before every Stop, and only the jumping lanes jump", () => {
  for (const c of REST) {
    const text = framesText(c), jumps = c.ways.length === 2;
    assert.equal(text.match(/TNT1 A 1\n    Stop\n/g).length, jumps ? 2 : 1, c.name);
    assert.equal(text.match(/    Stop\n/g).length, jumps ? 2 : 1, c.name);
    assert.equal(text.includes("A_Jump(128, \"Go\")"), jumps, c.name);
    assert.ok(!text.includes("fua_"), "whole tics alone");
  }
  assert.ok(decorateOf(CASES, framesText).includes("BAL1 D 14"));
  assert.ok(buildRestFramesPk3().toString("latin1").includes("decorate.txt"));
});

test("a clean link, threaded clients, slow ones and a lossy link, all at level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, !!c.threaded, c.stallUs ?? 0, c.loss ?? ""]),
    [["snap3", false, 0, ""], ["snap3threaded", true, 0, ""], ["snap3slow", false, 50000, ""],
      ["snap3ping100loss", false, 0, "5"]]);
  assert.ok(CONFIGS.every((c) => c.serverCvars.fua_snap_nolegacy === 3));
});
