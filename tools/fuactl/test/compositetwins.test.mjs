import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCompositeShareWad, FRAMES } from "../scenarios/compositeshare.mjs";
import { parseShows, judgeTwins } from "../scenarios/compositetwins.mjs";

const itself = () => Object.fromEntries(FRAMES.map((f) => [`ZXSH${f}0`, "ITSELF"]));

test("sharing on passes only with B showing A and the rest themselves", () => {
  assert.equal(judgeTwins("x", { ...itself(), ZXSHB0: "ZXSHA0" }, true).failed, 0);
  assert.match(judgeTwins("x", itself(), true).line, /ZXSHB0 shows ITSELF/);
  assert.match(judgeTwins("x", { ...itself(), ZXSHB0: "ZXSHA0", ZXSHC0: "ZXSHA0" }, true).line, /ZXSHC0 shows ZXSHA0/);
});

test("sharing off passes only with every composite showing itself", () => {
  assert.equal(judgeTwins("x", itself(), false).failed, 0);
  assert.match(judgeTwins("x", { ...itself(), ZXSHB0: "ZXSHA0" }, false).line, /ZXSHB0 shows ZXSHA0/);
  assert.match(judgeTwins("x", {}, false).line, /ZXSHA0 shows nothing reported/);
});

test("the command's lines are read by name", () => {
  const shows = parseShows("composite twins: 3 of 900 composites\nZXSHA0 shows itself\nZXSHB0 shows ZXSHA0\nZXSHZ0 shows nothing\n");
  assert.deepEqual(shows, { ZXSHA0: "ITSELF", ZXSHB0: "ZXSHA0", ZXSHZ0: "NOTHING" });
  assert.deepEqual(parseShows(undefined), {});
});

test("the wad holds eight composites, B a copy of A under other offsets", () => {
  const text = buildCompositeShareWad().toString("latin1");
  for (const f of FRAMES) assert.ok(text.includes(`ZXSH${f}0`), f);
  assert.ok(text.includes("Offset 40, 85"));
  assert.ok(text.includes("FlipX") && text.includes("Rotate 90") && text.includes("Style Add") && text.includes("Blend"));
});
