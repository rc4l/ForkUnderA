// [Doruk-Aksoy] skyboxwall's map and skyboxwallsave's verdicts, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSkyboxWallMap, TAG, BOXES, VANTAGES } from "../scenarios/skyboxwall.mjs";
import { judgeWall, DREW, SAME } from "../scenarios/skyboxwallsave.mjs";

test("the north wall copies the SkyCamCompat's tag, which its room's setup line names", () => {
  const text = buildSkyboxWallMap().textmap();
  assert.match(text, new RegExp(`special = 57;[^}]*arg1 = 5;[^}]*arg3 = ${TAG};`));
  assert.match(text, new RegExp(`special = 57;[^}]*arg0 = ${TAG};[^}]*arg1 = 2;`));
  assert.match(text, /type = 9083;/);
  assert.equal(BOXES.MAP01.wall.vantage, VANTAGES[0].name);
});

test("the save check fails a wall showing no skybox or changing through the load", () => {
  assert.equal(judgeWall("t", { sky: DREW + 1, kept: 0 }).failed, 0);
  assert.match(judgeWall("t", { sky: 1, kept: 0 }).line, /shows no skybox/);
  assert.match(judgeWall("t", { sky: DREW + 1, kept: SAME + 1 }).line, /differently after the save/);
  assert.match(judgeWall("t", { sky: null, kept: 0 }).line, /not taken/);
});

test("netskyboxwall finds the copy line and faults a client whose wall copies nothing or another slot", async () => {
  const { WALL_LINE, wallFaults, SKYBOX_CLASS } = await import("../scenarios/netskyboxwall.mjs");
  assert.ok(WALL_LINE >= 0);
  const row = { skybox: { class: SKYBOX_CLASS } };
  assert.deepEqual(wallFaults({ transferred: 2, serverTransferred: 2, row }), []);
  assert.match(wallFaults({ transferred: -1, serverTransferred: 2, row: undefined }).join(";"), /copies no portal/);
  assert.match(wallFaults({ transferred: 3, serverTransferred: 2, row }).join(";"), /not the server's 2/);
  assert.deepEqual(wallFaults({ transferred: 3, serverTransferred: 2, row, ownSlots: true }), []);
  assert.match(wallFaults({ transferred: -1, serverTransferred: 2, row, ownSlots: true }).join(";"), /copies no portal/);
  assert.match(wallFaults({ transferred: 2, serverTransferred: 2, row: { skybox: null } }).join(";"), /not the SkyCamCompat/);
});
