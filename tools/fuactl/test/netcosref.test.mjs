import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeCopies, buildCosRefPk3, SCRIPT, COLUMN, FX_CLASS, FINAL_ALPHA, TEMP_ALPHA, NEWREF, TEMPREF, SET_ACTOR_DATA, DECORATE } from "../scenarios/netcosref.mjs";

const row = (x, netid, alpha) => ({ c: FX_CLASS, x, y: 768, netid, alpha });
const good = [row(COLUMN.newRef, 300, FINAL_ALPHA), row(COLUMN.lastSpawned, 301, FINAL_ALPHA), row(COLUMN.unread, 0, 1), row(COLUMN.temp, 0, TEMP_ALPHA), row(COLUMN.tempKept, 302, FINAL_ALPHA), { c: "DoomPlayer", x: 256, netid: 1 }];

test("a client passes with both referenced copies networked at the last alpha and the unread one routed", () => {
  assert.deepEqual(judgeCopies(good), []);
  assert.match(judgeCopies([row(COLUMN.newRef, 0, 1), good[1], good[2]]).join(), /the newRef copy has NetID 0 and alpha 1/);
  assert.match(judgeCopies([good[0], row(COLUMN.lastSpawned, 301, 0.9), good[2]]).join(), /the lastSpawned copy has NetID 301 and alpha 0.9/);
  assert.match(judgeCopies([good[0], good[1], row(COLUMN.unread, 302, 1)]).join(), /the unread copy took NetID 302/);
  assert.match(judgeCopies([good[0], good[0], good[1], good[2]]).join(), /2 newRef copies, not 1/);
  assert.match(judgeCopies([...good.slice(0, 3), row(COLUMN.temp, 303, TEMP_ALPHA), good[4]]).join(), /^the temp copy has NetID 303/);
  assert.match(judgeCopies([...good.slice(0, 3), row(COLUMN.temp, 0, 1), good[4]]).join(), /^the temp copy has NetID 0 and alpha 1, not none and 0.25/);
  assert.match(judgeCopies([...good.slice(0, 4), row(COLUMN.tempKept, 0, 1)]).join(), /^the tempKept copy has NetID 0 and alpha 1/);
  assert.match(judgeCopies([]).join(), /0 newRef copies/);
  assert.match(judgeCopies(undefined).join(), /0 unread copies/);
});

test("the script spawns with FUA_NEWREF and FUA_TEMPREF, reads fua_LastSpawned, and the class is a +NONETID one", () => {
  assert.ok(SCRIPT.includes(NEWREF) && SCRIPT.includes(24147));
  assert.ok(SCRIPT.includes(TEMPREF) && SCRIPT.includes(SET_ACTOR_DATA));
  assert.ok(DECORATE.includes("+NONETID"));
  assert.ok(buildCosRefPk3().toString("latin1").includes("maps/MAP01.wad"));
});
