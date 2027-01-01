// [MGOOOOOO] netspawnlooks' comparison of a spawn's borrowed looks, and the hat over a view.
import test from "node:test";
import assert from "node:assert/strict";
import { decodePNGBytes, solidPNG } from "../src/pngcore.mjs";
import { ECHOES, judgeEchoes, hatInView } from "../scenarios/netspawnlooks.mjs";

const rows = (change = {}) => ECHOES.map(([c, , field]) => ({ c, [field]: field === "sprite" ? "BAL1A" : 0.5, ...change[c] }));

test("every look the server's spawn took has to be the client's too", () => {
  assert.ok(judgeEchoes(rows(), rows()).every((r) => r.ok));
  const off = judgeEchoes(rows({ ZxEchoAlpha: { alpha: 1 }, ZxEchoPicture: { sprite: "MISLA" } }), rows()).filter((r) => !r.ok);
  assert.deepEqual(off.map((r) => r.text), ["SXF_TRANSFERSPRITEFRAME: sprite MISLA, the server's BAL1A", "SXF_TRANSFERALPHA: alpha 1, the server's 0.5"]);
});

test("a mirror counts before its copy, and one never made is none", () => {
  const [name, , field] = ECHOES[1];
  const both = [...rows(), { c: name, [field]: 0.9, mirror: 1 }];
  assert.equal(judgeEchoes(both, rows())[1].ok, false);
  assert.match(judgeEchoes([], rows())[1].text, /alpha none, the server's 0\.5/);
});

test("a red hat before the eyes is seen, the wall behind it isn't", () => {
  assert.equal(hatInView(decodePNGBytes(solidPNG([220, 30, 30], 64))), true);
  assert.equal(hatInView(decodePNGBytes(solidPNG([120, 110, 90], 64))), false);
});
