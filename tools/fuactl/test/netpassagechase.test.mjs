import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, LIMIT } from "../scenarios/netpassagechase.mjs";
import { FAR, ROOM } from "../scenarios/passagechase.mjs";
import { FEWEST_ROUNDS, walkVerdict } from "../scenarios/netsmartchase.mjs";

test("one still drawn at the first mouth fails, and only level 3 is played", () => {
  const rounds = Array(FEWEST_ROUNDS).fill([]), late = [{ what: "PgWalk 7 800.00 units apart", apart: FAR - ROOM }];
  assert.match(walkVerdict("a", rounds, LIMIT, "Pg").line, /^PASS/);
  assert.match(walkVerdict("a", [...rounds, late], LIMIT, "Pg").line, /^FAIL/);
  assert.ok(CONFIGS.length === 2 && CONFIGS.every((c) => c.serverCvars.fua_snap_nolegacy === 3 && c.observers === 1));
});
