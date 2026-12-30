import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, facingVerdict } from "../scenarios/netfinechase.mjs";
import { FEWEST_ROUNDS, judgeWalk } from "../scenarios/netsmartchase.mjs";
import { buildLanesWad } from "../scenarios/smartchase.mjs";

const facing = (a, b, who = "ZxWalk20 7") => [{ what: `${who} facing ${a} on the server, ${b} on the client` }];

test("one walker facing another way in one round fails, anybody else doing so does not, and too few rounds judge nothing", () => {
  const alike = Array(FEWEST_ROUNDS).fill([]);
  assert.equal(facingVerdict("c", alike).failed, 0);
  assert.equal(facingVerdict("c", [...alike, facing(0, 180, "DoomPlayer 1")]).failed, 0);
  const off = facingVerdict("c", [...alike, facing(350, 10)]);
  assert.equal(off.failed, 1);
  assert.match(off.line, /^FAIL c: 1 walkers .* 20\.0 degrees/);
  assert.equal(facingVerdict("c", alike.slice(1)).failed, 1);
});

test("its walkers chase by A_fua_Chase alone, at snapshot level 3 with smart chase on", () => {
  const text = buildLanesWad("", { chase: "A_fua_Chase" }).toString("latin1");
  assert.match(text, / A_fua_Chase\n/);
  assert.doesNotMatch(text, / A_Chase|SMARTCHASE/);
  assert.match(buildLanesWad().toString("latin1"), / A_Chase\n/);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["fine", "fine-ping100"]);
  for (const c of CONFIGS) assert.deepEqual([c.serverCvars.fua_snap_nolegacy, c.serverCvars.sv_fua_smartchase], [3, 1]);
  assert.equal(typeof judgeWalk([]), "function");
});
