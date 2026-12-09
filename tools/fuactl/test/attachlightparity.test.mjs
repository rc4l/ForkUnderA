// [Doruk-Aksoy] The attached-light picture scenario: its carriers, with and without their lines, and the boxes each station is judged by.
import test from "node:test";
import assert from "node:assert/strict";
import { STATIONS, BOXES, SIDES, VANTAGES, GLDEFS, DEF_NAME, carriersDecorate } from "../scenarios/attachlightparity.mjs";

test("each carrier runs its station's lines, and the plain build none", () => {
  const lit = carriersDecorate(), plain = carriersDecorate(true);
  for (const st of STATIONS) {
    assert.ok(lit.includes(`actor ZxAttachParity_${st.name} `), st.name);
    assert.ok(plain.includes(`actor ZxAttachParity_${st.name} `), st.name);
    for (const l of st.lines) assert.ok(lit.includes(`TNT1 A 0 ${l}`) && !plain.includes(l), l);
  }
  assert.match(GLDEFS, new RegExp(`^pointlight ${DEF_NAME}$`, "m"));
  assert.deepEqual(VANTAGES.map((v) => v.name), STATIONS.map((st) => st.name));
  assert.deepEqual(SIDES.map((s) => s.name), ["uz", "vk", "uzplain", "vkplain"]);
});

test("a part a light changes must differ from no light on both sides, and the removed light must match none", () => {
  const boxes = BOXES.MAP01;
  for (const st of STATIONS) for (const part of ["pillar", "floor"]) {
    assert.equal(boxes[`${st.name}-${part}`].ceiling, 5);
    const changes = st.lit.includes(part);
    assert.equal(!!boxes[`${st.name}-${part}-feat`], changes, `${st.name} ${part}`);
    assert.equal(!!boxes[`${st.name}-${part}-ours`], changes, `${st.name} ${part}`);
    assert.equal(!!boxes[`${st.name}-${part}-dark`], st.lit.length === 0, `${st.name} ${part}`);
  }
  assert.deepEqual(boxes["removed-pillar-dark"].pair, ["vk", "vkplain"]);
  assert.equal(boxes["def-floor-ours"].floor, 1);
});
