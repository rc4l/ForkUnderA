import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { MAPS, FILE, buildShowcase } from "../fixtures/leveledit/showcase/showcase.mjs";

test("the showcase's pk3 is the one its maps and scripts make", () => {
  assert.equal(MAPS.length, 10);
  assert.ok(fs.readFileSync(FILE).equals(buildShowcase()), "run node fixtures/leveledit/showcase/showcase.mjs");
});
