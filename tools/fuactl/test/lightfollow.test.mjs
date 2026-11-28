import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLightFollowPk3, lightOffset, judgeOffsets, DECORATE, GLDEFS, MOVER, SPEED } from "../scenarios/lightfollow.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("the carrier starts moving and then holds one state, and GLDEFS gives its frame a light", () => {
  assert.match(DECORATE, new RegExp(`A_ChangeVelocity\\(${SPEED}, 0, 0, CVF_REPLACE\\)`));
  assert.match(DECORATE, /BAL1 B -1/);
  assert.match(GLDEFS, new RegExp(`object ${MOVER}\\n\\{\\n  frame BAL1 \\{ light ZXMOVERLIGHT \\}`));
});

test("the offset is the light's distance from its carrier in one snapshot", () => {
  const mover = { c: MOVER, x: 100, y: 50, vx: 8, vy: 0 };
  assert.deepEqual(lightOffset([mover, { c: "DynamicLight", x: 100, y: 50 }]), { offset: 0, moving: true });
  assert.deepEqual(lightOffset([mover, { c: "DynamicLight", x: 92, y: 50 }]), { offset: 8, moving: true });
  assert.deepEqual(lightOffset([{ c: "DynamicLight", x: 0, y: 0 }]), { fault: "no carrier" });
  assert.deepEqual(lightOffset([mover]), { fault: "no attached light" });
});

test("a light behind its carrier, a stopped carrier or a missing actor each fail", () => {
  assert.deepEqual(judgeOffsets([{ offset: 0, moving: true }, { offset: 0.005, moving: true }]), []);
  assert.deepEqual(judgeOffsets([{ offset: 8, moving: true }]), ["sample 0: the light sits 8.00 units from its carrier"]);
  assert.deepEqual(judgeOffsets([{ offset: 0, moving: false }]), ["sample 0: the carrier is not moving"]);
  assert.deepEqual(judgeOffsets([{ fault: "no carrier" }]), ["sample 0: no carrier"]);
});

test("the pk3 carries the map, the carrier and its light", () => {
  const names = readPk3(buildLightFollowPk3()).map((e) => e.name);
  for (const name of ["maps/MAP01.wad", "decorate.txt", "gldefs.txt"]) assert.ok(names.includes(name), name);
});
