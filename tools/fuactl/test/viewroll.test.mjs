import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { ROLL, UZDOOM_LEAN, LEAN_TOLERANCE, SCRIPT_ROLL, buildViewRollWad, wallFloorThreshold, wallFootRow, footLean, judgeLeans, pngsOldestFirst, UZDOOM_CHAIN, VIEW } from "../scenarios/viewroll.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

const DARK = 40, BRIGHT = 200;

// [Doruk-Aksoy] A w by h picture: dark ceiling and floor, a bright band 60 rows tall centred 20 rows above the middle and leaning `deg` degrees about it.
function picture(deg, w = 400, h = 300) {
  const data = Buffer.alloc(w * h * 3, DARK);
  const t = Math.tan((deg * Math.PI) / 180);
  for (let x = 0; x < w; x++) {
    const centre = h / 2 - 20 - (x - w / 2) * t;
    for (let y = Math.max(0, Math.round(centre - 30)); y < Math.min(h, Math.round(centre + 30)); y++) data.fill(BRIGHT, (y * w + x) * 3, (y * w + x) * 3 + 3);
  }
  return { w, h, channels: 3, colorType: 2, data };
}

test("script 1 rolls the activator, and the wad holds it", () => {
  assert.ok(SCRIPT_ROLL.includes(ACSF.SetActorRoll) && SCRIPT_ROLL.includes(Math.round((ROLL / 360) * 65536)));
  assert.equal(SCRIPT_ROLL.at(-1), PCD.TERMINATE);
  assert.ok(buildViewRollWad().length > 0);
  assert.ok(UZDOOM_CHAIN.includes("puke 1") && VIEW.every((v) => UZDOOM_CHAIN.includes(v)));
});

test("the wall's foot is found where the bright band ends, and its lean read from two columns", () => {
  const level = picture(0);
  const threshold = wallFloorThreshold(level);
  assert.equal(threshold, (DARK + BRIGHT) / 2);
  assert.equal(wallFootRow(level, 200, threshold), 160);
  assert.ok(Math.abs(footLean(level, threshold)) < 0.01);
  for (const deg of [20, -15]) assert.ok(Math.abs(footLean(picture(deg), threshold) - deg) < 0.5, `${deg}`);
  const blank = { ...level, data: Buffer.alloc(level.data.length, DARK) };
  assert.equal(wallFootRow(blank, 200, threshold), -1);
  assert.equal(footLean(blank, threshold), null);
});

test("an engine's pictures are judged against UZDoom's lean", () => {
  assert.deepEqual(judgeLeans(0, UZDOOM_LEAN), []);
  assert.deepEqual(judgeLeans(LEAN_TOLERANCE, UZDOOM_LEAN - LEAN_TOLERANCE), []);
  assert.match(judgeLeans(0, 0).join(), /rolled wall leans 0.0 degrees, not UZDoom's 20/);
  assert.match(judgeLeans(3, UZDOOM_LEAN).join(), /unrolled wall leans 3.0/);
  assert.match(judgeLeans(null, null).join(), /unrolled picture shows no wall foot.*rolled picture shows no wall foot/);
});

test("the UZDoom run's pictures are read oldest first", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "viewroll-test-"));
  try {
    fs.mkdirSync(path.join(dir, "try1"));
    for (const [name, ms] of [["b.png", 2000], ["a.png", 1000], ["note.txt", 3000]]) {
      const f = path.join(dir, "try1", name);
      fs.writeFileSync(f, "x");
      fs.utimesSync(f, new Date(ms), new Date(ms));
    }
    assert.deepEqual(pngsOldestFirst(dir).map((f) => path.basename(f)), ["a.png", "b.png"]);
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
});
