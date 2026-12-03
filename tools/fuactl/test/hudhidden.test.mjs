import { test } from "node:test";
import assert from "node:assert/strict";
import { PART, SET_HUD_HIDDEN, buildHudHiddenPk3, hideScript, judgeHidden, judgeNetplay, totalDraws } from "../scenarios/hudhidden.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

const RIGHT = { base: 60, otherBase: 58, coop: 36, otherCoop: 58, both: 30, shown: 60, mapShown: 60, mapBoth: 30, prev: [0, 1, 3, 0] };

test("the total draws are read from fua_2d_list", () => {
  assert.equal(totalDraws("  0: 0,0 1024x640 X alpha 1.00 target 0\n57 2D draws, 1 of them a quarter of the screen or more\n"), 57);
  assert.equal(totalDraws(""), null);
  assert.equal(totalDraws(undefined), null);
});

test("the readings pass only when the caller alone loses each part and gets them back", () => {
  assert.deepEqual(judgeHidden(RIGHT), []);
  assert.deepEqual(judgeHidden({ ...RIGHT, coop: 60, both: 60, mapBoth: 60, prev: [0, 0, 0, 0] }), [
    "hiding the co-op info left 60 draws of 60",
    "hiding the target's name too left 60 draws of 60",
    "after the map change the co-op info and the name were not shown (60 draws, 60 hidden)",
    "hiding both returned 0, not 1",
    "showing both returned 0, not 3",
  ]);
  assert.deepEqual(judgeHidden({ ...RIGHT, otherCoop: 40 }), ["the other client's draws went from 58 to 40, where only the caller's HUD should change"]);
  assert.deepEqual(judgeHidden({ ...RIGHT, shown: 36 }), ["showing both again drew 36, not 60"]);
  assert.deepEqual(judgeHidden({ ...RIGHT, prev: [0, 1, 3, 3] }), ["the call after the map change returned 3, not 0"]);
  assert.deepEqual(judgeHidden({ ...RIGHT, both: null }), ["a client's frame listed no 2D draws"]);
});

test("the clientside script keeps fua_SetHudHidden's result in the client's own user cvar", () => {
  const words = hideScript();
  const at = words.indexOf(SET_HUD_HIDDEN);
  assert.deepEqual(words.slice(at - 4, at + 1), [PCD.PUSHSCRIPTVAR, 0, PCD.CALLFUNC, 1, SET_HUD_HIDDEN]);
  assert.deepEqual(words.slice(at + 1, at + 4), [PCD.CALLFUNC, 3, ACSF.SetUserCVar]);
  const text = buildHudHiddenPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("maps/MAP02.wad") && text.includes("user int zx_hud_prev"));
});

test("the judge hides on the viewer, reads both clients and changes the map", async () => {
  const sent = [];
  const totals = { viewer: [60, 36, 30, 60, 60, 30], other: [58, 58] };
  const prevs = [0, 1, 3, 3, 0, 3];
  const run = async (who, cmd) => {
    sent.push(`${who} ${cmd}`);
    if (cmd === "fua_2d_list") return `${totals[who].shift()} 2D draws, 0 of them a quarter of the screen or more`;
    if (cmd === "zx_hud_prev") return `"zx_hud_prev" is "${prevs.shift()}"`;
    return "";
  };
  let changed = 0;
  const set = { server: { c: "server" }, clients: [{ c: "viewer" }, { c: "other" }] };
  const r = await judgeNetplay(set, "MAP01 lan", {}, { run, wait: async () => {}, mapChange: async () => { changed++; } });
  assert.equal(r.failed, 0, r.line);
  assert.equal(changed, 1);
  assert.ok(sent.includes(`viewer puke 1 ${PART.coopinfo}`) && sent.includes("viewer puke 1 3") && sent.includes("viewer puke 1 0"));
  assert.ok(!sent.some((s) => s.startsWith("other puke")));
});
