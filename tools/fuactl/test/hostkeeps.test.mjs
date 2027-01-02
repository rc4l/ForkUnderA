import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, judgeBeside } from "../scenarios/hostkeeps.mjs";

test("hostkeeps passes a game that is copy 1 and whose closed file is free, and names each miss", () => {
  assert.match(judgeBeside("x", { copy: 0, hosted: true }, true), /a file it closed is free/);
  assert.match(judgeBeside("x", { copy: 0, hosted: true }, false), /no other system keeps a held file/);
  assert.equal(judgeBeside("x", { copy: 1, hosted: true, held: "EBUSY" }), "FAIL x: a game started beside a server plays as copy 2 on this machine, not 1; its server keeps a file the game has closed (EBUSY)");
  assert.equal(judgeBeside("x", { copy: 0, hosted: false, held: "EBUSY" }), "FAIL x: the game never joined the server it started");
  assert.deepEqual(CONFIGS.map((c) => c.name), ["beside"]);
});
