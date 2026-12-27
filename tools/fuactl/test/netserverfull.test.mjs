// [Kaori-Chani] netserverfull's own judgement, with no engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildServerFullWad, judgeFull, oddLines, TRIES } from "../scenarios/netserverfull.mjs";

test("told every time, with nothing odd and the player still in, passes", () => {
  assert.deepEqual(judgeFull({ refused: TRIES, odd: oddLines("map loaded\nplayer joined\n"), playing: true }), []);
  assert.ok(buildServerFullWad().length > 0);
});

test("each fault names itself", () => {
  assert.deepEqual(oddLines("a\nUnknown challenge (9) from x. Ignoring IP for 10 seconds.\n"), ["Unknown challenge (9) from x. Ignoring IP for 10 seconds."]);
  assert.deepEqual(oddLines(undefined), []);
  assert.deepEqual(judgeFull({ refused: 0, odd: ["x"], playing: false }), [`0 of ${TRIES} connects were told the server is full`, 'the server logged "x"', "the client already playing is gone"]);
});
