import test from "node:test";
import assert from "node:assert/strict";
import { decodePNGBytes, px } from "../src/pngcore.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { BANDS, bandedSky, buildRtSkyBelowMap, buildRtSkyBelowWad } from "../scenarios/rtskybelow.mjs";

test("the sky is its upper band's colour down to the middle and its lower's from there", () => {
  const img = decodePNGBytes(bandedSky());
  const row = (y) => Array.from(px(img, 10, y)).slice(0, 3);
  assert.deepEqual([row(0), row(BANDS.height / 2 - 1)], [BANDS.upper, BANDS.upper]);
  assert.deepEqual([row(BANDS.height / 2), row(BANDS.height - 1)], [BANDS.lower, BANDS.lower]);
});

test("the room has a sky floor and one mirror, its north wall", () => {
  const m = buildRtSkyBelowMap();
  assert.equal(m.sectors[0].texturefloor, "F_SKY1");
  const mirrors = m.lines.filter((l) => l.special === SPECIAL.Line_Mirror);
  assert.equal(mirrors.length, 1);
  assert.ok([mirrors[0].v1, mirrors[0].v2].every((v) => m.vertices[v].y === 1024));
  assert.ok(buildRtSkyBelowWad().toString("latin1").includes("TBANDS"));
});
