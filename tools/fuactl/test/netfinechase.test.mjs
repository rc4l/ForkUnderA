import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, facingVerdict, MAX_TURN } from "../scenarios/netfinechase.mjs";
import { judgeWalk } from "../scenarios/netsmartchase.mjs";
import { buildLanesWad } from "../scenarios/smartchase.mjs";

const facing = (a, b, who = "ZxWalk20 7") => [{ what: `${who} facing ${a} on the server, ${b} on the client` }];

test("a walker facing within one step's turn of the server's way passes, one further round fails, and nobody else is judged", () => {
  assert.equal(facingVerdict("c", [facing(350, 10)]).failed, 0);
  assert.equal(facingVerdict("c", [facing(0, MAX_TURN), facing(0, 180, "DoomPlayer 1")]).failed, 0);
  const far = facingVerdict("c", [facing(0, 10), facing(90, 90 + MAX_TURN + 1)]);
  assert.equal(far.failed, 1);
  assert.match(far.line, /^FAIL c: faced .* 2 readings/);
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
