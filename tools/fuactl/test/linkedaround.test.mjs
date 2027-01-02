// [Doruk-Aksoy] linkedpoly, linkedeye and linkedautomap, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { ENGINE_THING } from "../src/doomnums.mjs";
import { readWad } from "../src/udmf.mjs";
import * as poly from "../scenarios/linkedpoly.mjs";
import * as eye from "../scenarios/linkedeye.mjs";
import * as automap from "../scenarios/linkedautomap.mjs";

const FIX = 65536;
const text = (wadFile, name) => String(readWad(wadFile).find((l) => l.name === name).data);

test("linkedpoly: each lane has its polyobject's anchor and spawn and two linked lines", () => {
  const map = text(poly.buildLinkedPolyWad(), "TEXTMAP");
  for (const type of [ENGINE_THING.PolyAnchor, ENGINE_THING.PolySpawn]) assert.equal(map.split(`type = ${type};`).length - 1, poly.LANES.length);
  assert.equal(map.split("arg2 = 3;").length - 1, 2 * poly.LANES.length);
});

const rolled = (shift) => poly.LANES.flatMap((_, i) => Array.from({ length: poly.TICS }, (_, t) => `linkedpoly ${[i, t, (poly.FAR_X + t) * FIX, (poly.outY(i) + shift) * FIX, 0, 0, 0, 0, 0].join(" ")} `)).join("\n");
const c = { rpc: async () => ({ links: Array(2 * poly.LANES.length).fill({}) }) };
const deps = { waitTics: async () => {}, exec: async () => {}, waitInLevel: async () => {} };
test("linkedpoly passes things out where the slide put them and fails ones that came out where it was", async () => {
  const run = (log) => poly.judgeLaunch(c, { log: "" }, "vk", {}, { read: () => log, theirs: () => poly.readLog(rolled(0)), ...deps });
  assert.equal((await run(rolled(0))).failed, 0);
  const moved = await run(rolled(poly.SLIDE));
  assert.ok(moved.failed === 1 && /slid: came out/.test(moved.line) && /parts from UZDoom/.test(moved.line));
  assert.match((await run("")).line, /0 of 40 tics/);
});

test("linkedeye: a sound is judged by where it is listed", () => {
  const at = (s, dx) => `${s.name} at (${(s.x + dx).toFixed(5)}, 20.00000, ${s.y.toFixed(5)}), channel 0`;
  assert.deepEqual(eye.judgeSounds(eye.SOUNDS.map((s) => at(s, 0)).join("\n")), []);
  assert.equal(eye.judgeSounds(at(eye.SOUNDS[0], 4000)).length, 2);
});

test("linkedeye: a fall is right only on its line, in the room its height is in", () => {
  const view = (z, far) => ({ x: eye.FALL.x + (far ? 4096 : 0), y: eye.FALL.y, z });
  const good = Array.from({ length: 40 }, (_, i) => view(236 + i, 236 + i > 256));
  assert.deepEqual(eye.judgeFall(good), []);
  assert.match(eye.judgeFall([...good, view(250, true)])[0], /1 of 41 views/);
  assert.match(eye.judgeFall(good.slice(30))[0], /0 just under/);
  assert.deepEqual(eye.judgeChase(eye.CHASES[0], { viewx: eye.CHASES[0].eye.x, viewy: eye.CHASES[0].eye.y }), []);
  assert.equal(eye.judgeChase(eye.CHASES[0], { viewx: 572, viewy: 0 }).length, 1);
  assert.ok(readWad(eye.buildLinkedEyeWad()).some((l) => l.name === "SNDINFO"));
});

test("linkedautomap: every line is known from the start", () => {
  assert.ok(automap.buildLinkedAutomapMap().lines.every((l) => l.mapped === true) && automap.buildLinkedAutomapWad().length > 0);
});

// [Doruk-Aksoy] A picture of one or two rooms' outlines, the second beside the first.
function picture(rooms, top) {
  const w = 1280, data = Buffer.alloc(w * 720 * 3, 100);
  for (let r = 0; r < rooms; r++) for (let i = 0; i < 100; i++) for (const [x, y] of [[i, 0], [i, 99], [0, i], [99, i]]) data.fill(0, 3 * ((top + y) * w + 300 + 100 * r + x), 3 * ((top + y) * w + 300 + 100 * r + x) + 3);
  return { w, h: 720, channels: 3, colorType: 2, data };
}
test("linkedautomap holds the lines to UZDoom's wherever the status bar puts them, and misses a room", async () => {
  const run = (ours) => automap.judgeLaunch({ rpc: async () => ({}) }, {}, "vk", {}, { frames: () => ({ files: Object.fromEntries(automap.VANTAGES.map((v) => [v.name, "uz"])) }), take: async () => ours, read: (f) => (f === "uz" ? picture(2, 300) : picture(f, 242)), exec: async () => {}, waitTics: async () => {} });
  assert.equal((await run(2)).failed, 0);
  assert.match((await run(1)).line, /from lower, \d\d% of UZDoom's lines are drawn/);
  assert.match((await run(null)).line, /no picture from upper/);
});
