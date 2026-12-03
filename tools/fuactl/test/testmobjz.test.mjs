import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { buildMap, buildPk3, endings, judge, readProbe, runInUzdoom, POSTS, DROPPER, POST_HEIGHT, DROP_HEIGHT, PROBE_TIC } from "../scenarios/testmobjz.mjs";

test("each post has a dropper above it, higher than the post", () => {
  const things = buildMap().things;
  for (const p of POSTS) {
    assert.ok(things.some((t) => t.x === p.x && t.type === p.ednum));
    assert.ok(things.some((t) => t.x === p.x && t.type === DROPPER && t.height === DROP_HEIGHT));
  }
  assert.ok(DROP_HEIGHT > POST_HEIGHT);
});

test("the pk3 holds the DECORATE, and the probe only goes to UZDoom", () => {
  assert.ok(buildPk3().toString("latin1").includes("+NONSHOOTABLE"));
  assert.ok(!buildPk3().toString("latin1").includes("zscript.txt"));
  assert.ok(buildPk3({ probe: true }).toString("latin1").includes(`maptime != ${PROBE_TIC}`));
});

test("a dropper's ending is read from its marker's height, or from the dropper itself", () => {
  const [solid, ghost] = POSTS;
  assert.deepEqual(endings([{ c: "ZxMark", x: solid.x, z: POST_HEIGHT }, { c: "ZxMark", x: ghost.x, z: 0 }]), { solid: "post", nonshootable: "floor" });
  assert.deepEqual(endings([{ c: "ZxDropper", x: solid.x, z: POST_HEIGHT }]), { solid: "unexploded", nonshootable: "gone" });
});

test("a post whose missile ends otherwise than UZDoom's fails", () => {
  assert.equal(judge("x", { solid: "unexploded", nonshootable: "floor" }).failed, 0);
  assert.equal(judge("x", { solid: "unexploded", nonshootable: "unexploded" }).line, "FAIL x: the missile over the nonshootable post ended unexploded, UZDoom's floor");
});

test("UZDoom is judged by its probe's lines", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "testmobjz-test-"));
  assert.deepEqual(readProbe("zxthing ZxMark 512 64"), [{ c: "ZxMark", x: 512, z: 64 }]);
  const r = runInUzdoom({ dir, run: () => `zxthing ZxDropper ${POSTS[0].x} ${POST_HEIGHT}\nzxthing ZxMark ${POSTS[1].x} 0` });
  assert.equal(r.failed, 0);
});
