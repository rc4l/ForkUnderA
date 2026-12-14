import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSavePicWad, walkKeys, judgeSavePic, summonSpot, materialBytes, NEW_THINGS, STEPS, GK_DOWN, GK_UP, SAME, DREW, KEPT_BYTES, MATERIAL_TAG } from "../scenarios/savepicmaterials.mjs";

test("savepicmaterials: the wad is MAP01 in UDMF, and the summon spots stay inside its room", () => {
  const bytes = buildSavePicWad().toString("latin1");
  assert.ok(bytes.includes("MAP01") && bytes.includes("TEXTMAP"));
  for (let i = 0; i < NEW_THINGS.length; i++) {
    const s = summonSpot(i);
    assert.ok(s.x > 64 && s.x < 1024 - 64 && s.y + 64 < 1024, `spot ${i}`);
  }
});

// [Doruk-Aksoy] The walk alternates down and up, so every step lands on another row.
test("savepicmaterials: the walk alternates down and up for every step", () => {
  const keys = walkKeys();
  assert.equal(keys.length, STEPS);
  assert.deepEqual(walkKeys(4), [GK_DOWN, GK_UP, GK_DOWN, GK_UP]);
  for (let i = 1; i < keys.length; i++) assert.notEqual(keys[i], keys[i - 1]);
});

test("savepicmaterials: passes only when the new things drew and match the remade frame", () => {
  assert.match(judgeSavePic("a", { drew: DREW, stale: SAME }).line, /^PASS a:/);
  assert.equal(judgeSavePic("a", { drew: DREW, stale: SAME }).failed, 0);
  assert.match(judgeSavePic("a", { drew: null, stale: 0 }).line, /^FAIL a: a capture came back empty$/);
  assert.match(judgeSavePic("a", { drew: 0.2, stale: null }).line, /^FAIL a: a capture came back empty$/);
  assert.match(judgeSavePic("a", { drew: 0.01, stale: 0 }).line, /^FAIL a: the summons and keys changed the frame by only 0\.0100/);
  const stale = judgeSavePic("a", { drew: 0.2, stale: 0.3 });
  assert.match(stale.line, /^FAIL a: after the save list's pictures came and went, the new things drew 0\.3000 apart/);
  assert.equal(stale.failed, 1);
});

// [Doruk-Aksoy] The memory check fails first and alone, as the old build's kept pictures do on every run where the picture check is down to chance.
test("savepicmaterials: fails when the walk kept its pictures or no reading came back", () => {
  assert.equal(materialBytes([{ name: "gpu/mem/tag/other", last: 5 }, { name: MATERIAL_TAG, last: 7e6 }]), 7e6);
  assert.equal(materialBytes([{ name: "gpu/mem/tag/other", last: 5 }]), null);
  assert.equal(materialBytes(null), null);
  assert.equal(materialBytes([{ name: MATERIAL_TAG, last: null }]), null);
  assert.match(judgeSavePic("a", { drew: 0.2, stale: 0, kept: null }).line, /^FAIL a: fua_stats printed no gpu\/mem\/tag\/fua material reading$/);
  const leak = judgeSavePic("a", { drew: 0.2, stale: 0, kept: KEPT_BYTES + 1 });
  assert.match(leak.line, /^FAIL a: the material textures grew by 0\.3 MB over the walk/);
  assert.equal(leak.failed, 1);
  assert.match(judgeSavePic("a", { drew: 0.2, stale: 0, kept: KEPT_BYTES }).line, /^PASS a: the walk's pictures were let go \(0\.3 MB kept\)/);
});
