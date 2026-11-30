import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, TAG, BARREL_TID, UZDOOM_HEIGHTS, UZDOOM_CHAIN, buildScript, buildSpecialsWad, parseHeights, judgeHeights } from "../scenarios/linespecials.mjs";
import { PCD } from "../src/acs.mjs";

test("each special 256 to 270 has its case, and the script reads every tagged sector's two heights", () => {
  const specials = CASES.map((c) => c.special);
  for (let n = 256; n <= 270; n++) assert.ok(specials.includes(n), `${n}`);
  assert.equal(UZDOOM_HEIGHTS.length, CASES.length);
  const script = buildScript();
  assert.ok(script.includes(BARREL_TID) && script.includes(119));
  assert.equal(script.filter((w) => w === PCD.GETSECTORFLOORZ).length, CASES.length);
  assert.equal(script.filter((w) => w === PCD.GETSECTORCEILINGZ).length, CASES.length);
  assert.equal(TAG(0), 1);
  assert.ok(buildSpecialsWad().length > 0 && UZDOOM_CHAIN.includes("puke 1"));
});

test("the heights are read back and held to UZDoom's", () => {
  const fx = (v) => v * 65536;
  const log = `heights ${UZDOOM_HEIGHTS.flat().map(fx).join(" ")}`;
  assert.deepEqual(parseHeights(log), UZDOOM_HEIGHTS);
  assert.deepEqual(judgeHeights(parseHeights(log)), []);
  assert.equal(parseHeights("nothing"), null);
  assert.match(judgeHeights(null).join(), /logged no heights/);
  assert.match(judgeHeights([[1, 2]], null).join(), /no UZDoom reference/);
  const moved = UZDOOM_HEIGHTS.map((h) => h.slice());
  moved[3] = [128, 128];
  assert.match(judgeHeights(moved).join(), /Floor_RaiseToCeiling \(259\) left floor 128 ceiling 128, not UZDoom's 112 128/);
});

test("the netgame: each machine's sectors by tag, held to the reference case by case, a late joiner included", async () => {
  const { STARTS, heightsOf, judgeMachine, judgeNetplay, buildNetSpecialsWad } = await import("../scenarios/netlinespecials.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetSpecialsWad().length > 0);
  const rows = (heights) => [{ i: 0, floor: 0, ceiling: 256 }, ...heights.map(([floor, ceiling], k) => ({ i: TAG(k), floor, ceiling }))];
  assert.deepEqual(heightsOf(rows(UZDOOM_HEIGHTS)), UZDOOM_HEIGHTS);
  assert.deepEqual(heightsOf(null), CASES.map(() => null));
  assert.deepEqual(judgeMachine(UZDOOM_HEIGHTS, UZDOOM_HEIGHTS), []);
  assert.match(judgeMachine(CASES.map(() => null), UZDOOM_HEIGHTS).join(), /Floor_LowerToHighestEE \(256\) holds nothing, not 0 224/);
  const member = (role, heights) => ({ role, c: { rpc: async () => ({ sectors: rows(heights) }) } });
  const sent = [];
  const deps = { exec: async (c, t) => { sent.push(t); return ""; }, waitTics: async () => {}, join: async () => member("latejoin", UZDOOM_HEIGHTS) };
  const good = await judgeNetplay({ server: member("server", UZDOOM_HEIGHTS), clients: [member("player", UZDOOM_HEIGHTS)] }, "MAP01 lan", {}, deps);
  assert.equal(good.failed, 0, good.line);
  assert.deepEqual(sent, ["puke 1"]);
  const stale = UZDOOM_HEIGHTS.map((h) => h.slice());
  stale[0] = [96, 224];
  const bad = await judgeNetplay({ server: member("server", UZDOOM_HEIGHTS), clients: [member("player", UZDOOM_HEIGHTS)] }, "MAP01 lan", {},
    { ...deps, join: async () => member("latejoin", stale) });
  assert.match(bad.line, /the late joiner: Floor_LowerToHighestEE \(256\) holds 96 224, not 0 224/);
});
