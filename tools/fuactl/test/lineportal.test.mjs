// [Doruk-Aksoy] lineportal's maps, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinePortalMap, PORTAL_ID, DEST_ID, BOXES, VANTAGES } from "../scenarios/lineportal.mjs";

test("the yard's north wall is a visual Line_SetPortal naming the far room's wall", () => {
  for (const edge of ["south", "west"]) {
    const text = buildLinePortalMap(edge).textmap();
    assert.match(text, new RegExp(`special = 156;[^}]*id = ${PORTAL_ID};[^}]*arg0 = ${DEST_ID};[^}]*arg1 = ${PORTAL_ID};[^}]*arg2 = 0;`));
    assert.equal(text.match(new RegExp(`id = ${DEST_ID};`, "g")).length, 1);
    assert.match(text, /type = 48;/);
  }
  assert.equal(BOXES.MAP01.portal.vantage, VANTAGES[0].name);
  assert.equal(BOXES.MAP02.portal.vantage, VANTAGES[0].name);
});
