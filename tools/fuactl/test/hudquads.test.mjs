import test from "node:test";
import assert from "node:assert/strict";
import { readHud, diffQuad, diffHud, hudVerdict } from "../src/hudquads.mjs";

const quad = (over = {}) => ({ m: "STBAR", x: 0, y: 688, w: 1280, h: 32, r: 1, g: 1, b: 1, a: 1, t: 0, k: 0, bl: 0, s: 1, ...over });
const hud = (quads, over = {}) => ({ w: 1280, h: 720, recorded: true, quads, ...over });

test("a HUD read asks ui.hud for the script's quads unless told otherwise, and reads an old engine's silence as empty", async () => {
  const asked = [];
  const c = { rpc: async (m, a) => { asked.push([m, a]); return { w: 640, h: 480, recorded: true, quads: [quad()] }; } };
  assert.deepEqual(await readHud(c), { w: 640, h: 480, recorded: true, quads: [quad()] });
  await readHud(c, { script: false });
  assert.deepEqual(asked, [["ui.hud", { script: true }], ["ui.hud", { script: false }]]);
  assert.deepEqual(await readHud({ rpc: async () => null }), { w: 0, h: 0, recorded: false, quads: [] });
});

test("a quad differs by its texture, kind, blend, translation or script mark exactly, its place past the tolerance and its colour past a 255th", () => {
  assert.deepEqual(diffQuad(quad(), quad({ x: 0.4, a: 0.995 })), []);
  assert.deepEqual(diffQuad(quad(), quad({ m: "MEDIA0", t: 2, x: 1, a: 0.5 })), ['m "STBAR"/"MEDIA0"', "t 0/2", "x 0/1", "a 1/0.5"]);
  assert.deepEqual(diffQuad(quad(), quad({ x: 1 }), { tolerance: 2 }), []);
  assert.deepEqual(diffQuad({}, {}), []);
});

test("two HUDs differ by recording, screen, count and each quad, up to a limit", () => {
  assert.deepEqual(diffHud(hud([quad()]), hud([quad()])), []);
  assert.deepEqual(diffHud(hud([]), hud([], { recorded: false })), ["a HUD is not recorded: true/false"]);
  assert.deepEqual(diffHud(hud([]), hud([], { w: 1024 })), ["screens 1280x720/1024x720"]);
  assert.deepEqual(diffHud(hud([quad(), quad()]), hud([quad({ y: 600 })])), ["2/1 quads", "quad 0 (STBAR): y 688/600"]);
  assert.deepEqual(diffHud(hud([quad({ m: "" })]), hud([quad({ m: "", r: 0 })])), ["quad 0 (fill): r 1/0"]);
  const many = Array.from({ length: 12 }, () => quad());
  assert.equal(diffHud(hud(many), hud(many.map(() => quad({ x: 5 }))), { limit: 3 }).length, 3);
});

test("a HUD passes against its reference only with quads to match", () => {
  assert.deepEqual(hudVerdict("t hosted player 0", hud([quad()]), hud([quad()])), { line: "PASS t hosted player 0: its HUD matches, 1 quads", failed: 0 });
  assert.deepEqual(hudVerdict("t", hud([quad()]), hud([quad({ h: 40 })])), { line: "FAIL t: its HUD differs (reference/this): quad 0 (STBAR): h 32/40", failed: 1 });
  assert.equal(hudVerdict("t", hud([]), hud([])).line, "FAIL t: its HUD differs (reference/this): the reference HUD has no quads");
});
