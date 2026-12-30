// [Doruk-Aksoy] skywraps's skies: a width that leaves part of a wrap over and one wider than the dome, each filled end to end.
import { test } from "node:test";
import assert from "node:assert/strict";
import { WIDTHS, skyTexture, BOXES, VANTAGES } from "../scenarios/skywraps.mjs";

test("skywraps's widths do not divide the dome's 1024", () => {
  for (const w of Object.values(WIDTHS)) assert.notEqual(1024 % w, 0);
});

test("skywraps's pieces cover the whole sky", () => {
  for (const w of Object.values(WIDTHS)) {
    const starts = [...skyTexture("S", w).matchAll(/RSKY1, (\d+)/g)].map((m) => Number(m[1]));
    assert.deepEqual(starts, starts.map((_, i) => i * 256));
    assert.ok(starts.at(-1) + 256 >= w);
  }
});

test("skywraps judges every way around on every map", () => {
  for (const map of Object.keys(WIDTHS)) assert.equal(Object.keys(BOXES[map]).length, VANTAGES.length);
});
