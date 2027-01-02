import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeBrowserGlideFrom, listFaults, pressAt, rowsOff } from "../scenarios/browserglide.mjs";

const GOOD = { bar: {}, moving: true, off: 0.3, wanted: "Room 04", chosen: "Room 04", rest: 0 };

test("how far a list stands off its rows is the nearer way round", () => {
  assert.equal(rowsOff(100, 100, 20), 0);
  assert.equal(rowsOff(100, 105, 20), 0.25);
  assert.equal(rowsOff(100, 75, 20), -0.25);
  assert.ok(Math.abs(rowsOff(100, 74, 20) + 0.3) < 1e-9);
});

test("the press is in the row as it is seen and in its neighbour's place at rest", () => {
  for (const off of [0.3, -0.3]) {
    const seen = 100, rest = seen - off * 20, y = pressAt(seen, 20, off);
    assert.ok(y >= seen - 6 && y < seen + 14);
    assert.ok(y < rest - 6 || y >= rest + 14);
  }
});

test("a list that glides passes, and each way it may not is told", () => {
  assert.deepEqual(listFaults("room", GOOD), []);
  assert.match(listFaults("room", { missing: "HOST" })[0], /no "HOST"/);
  assert.match(listFaults("room", { shown: 2 })[0], /shows 2 rows/);
  assert.match(listFaults("room", { bar: undefined })[0], /no bar/);
  assert.match(listFaults("room", { ...GOOD, moving: false })[0], /whole row at a time/);
  assert.match(listFaults("room", { ...GOOD, off: null, chosen: "" })[0], /only ever stood on a row/);
  assert.match(listFaults("room", { ...GOOD, chosen: "Room 05" })[0], /"Room 04".*chose "Room 05"/);
  assert.match(listFaults("room", { ...GOOD, rest: 0.4 })[0], /0\.40 rows off/);
  assert.deepEqual(listFaults("room", { ...GOOD, rest: undefined }), []);
});

test("the verdict", () => {
  assert.equal(judgeBrowserGlideFrom("x", []).failed, 0);
  assert.match(judgeBrowserGlideFrom("x", ["a", "b"]).line, /^FAIL x: a; b$/);
});
