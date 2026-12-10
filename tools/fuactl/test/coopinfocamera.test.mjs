import { test } from "node:test";
import assert from "node:assert/strict";
import { SCRIPTS, SPOT_TID, MONSTER_TID, buildCoopInfoCameraPk3, judgeCoopCamera, judgeNetplay } from "../scenarios/coopinfocamera.mjs";
import { PART } from "../scenarios/hudhidden.mjs";

const RIGHT = { base: 24, spot: 24, scriptHidden: 0, noCoop: 0, monster: 24, back: 24, spy: 23 };

test("the readings pass only when every camera lists the teammate alone and the switches still hide it", () => {
  assert.deepEqual(judgeCoopCamera(RIGHT), []);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, spot: 0, monster: 0 }), [
    "under a map-spot camera the co-op info drew 0, not the teammate's 24",
    "under a monster camera the co-op info drew 0, not the teammate's 24 (the client's own entry is listed when it is more)",
  ]);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, monster: 47 }), ["under a monster camera the co-op info drew 47, not the teammate's 24 (the client's own entry is listed when it is more)"]);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, base: 0, spot: 0, monster: 0, back: 0 }), ["with no camera the co-op info drew nothing (0)"]);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, noCoop: 24, scriptHidden: 24, spy: 0 }), [
    "spying on the teammate the co-op info drew nothing, where it lists the client",
    "sv_nocoopinfo left 24 co-op info draws under the camera",
    "fua_SetHudHidden left 24 co-op info draws under the camera",
  ]);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, back: 12 }), ["back on the player the co-op info drew 12, not 24"]);
  assert.deepEqual(judgeCoopCamera({ ...RIGHT, spot: null }), ["a client's frame listed no 2D draws"]);
});

test("the map holds the map spot and the dormant monster the scripts look through", () => {
  const text = buildCoopInfoCameraPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("user int zx_hud_prev"));
});

test("the judge moves the viewer's camera, toggles its co-op info and the server's switch, and spies", async () => {
  const sent = [];
  // [Doruk-Aksoy] Each reading is a pair, cl_drawcoopinfo on then off.
  const pairs = [[60, 36], [60, 36], [36, 36], [36, 36], [60, 36], [60, 36], [59, 36]];
  const totals = pairs.flat();
  const run = async (who, cmd) => {
    sent.push(`${who} ${cmd}`);
    if (cmd === "fua_2d_list") return `${totals.shift()} 2D draws, 0 of them a quarter of the screen or more`;
    return "";
  };
  const set = { server: { c: "server" }, clients: [{ c: "viewer" }, { c: "other" }] };
  const r = await judgeNetplay(set, "MAP01 lan", {}, { run, wait: async () => {} });
  assert.equal(r.failed, 0, r.line);
  for (const s of [`viewer puke ${SCRIPTS.spot}`, `viewer puke ${SCRIPTS.monster}`, `viewer puke ${SCRIPTS.off}`, `viewer puke ${SCRIPTS.hide} ${PART.coopinfo}`,
    `viewer puke ${SCRIPTS.hide} 0`, "server sv_nocoopinfo 1", "server sv_nocoopinfo 0", "viewer spynext", "viewer spycancel"]) assert.ok(sent.includes(s), s);
  assert.ok(!sent.some((s) => s.startsWith("other ")));
  assert.notEqual(SPOT_TID, MONSTER_TID);
});
