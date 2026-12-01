import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, READS, TAG, BARREL_TID, STOPPER_TID, PROBE, ANIMDEFS, UZDOOM_HEIGHTS, UZDOOM_HEALTH, UZDOOM_CHAIN, buildScript, buildFreezeScript, buildSpecialsWad,
  buildSpecialsMap, parseHeights, judgeHeights, parseHealth, judgeHealth, buildLinkScript, LINKED_TAG, AFTER_TID } from "../scenarios/linespecials.mjs";
import { PCD } from "../src/acs.mjs";

test("each special 105, 106, 256 to 280 and 284 has its case, and the script reads every sector's two heights and the probe's health", () => {
  const specials = CASES.map((c) => c.special);
  for (const n of [105, 106, ...Array.from({ length: 15 }, (_, k) => 256 + k), 271, 272, 273, 274, 275, 276, 279, 280, 284]) assert.ok(specials.includes(n), `${n}`);
  assert.equal(UZDOOM_HEIGHTS.length, READS.length);
  assert.equal(READS.length, CASES.length + 6);
  const script = buildScript();
  assert.ok(script.includes(BARREL_TID) && script.includes(STOPPER_TID) && script.includes(119) && script.includes(PROBE.tid));
  assert.ok(script.includes(PCD.TIMER) && script.includes(PCD.MODULUS));
  assert.equal(script.filter((w) => w === PCD.GETSECTORFLOORZ).length, READS.length);
  assert.equal(script.filter((w) => w === PCD.GETSECTORCEILINGZ).length, READS.length);
  assert.equal(TAG(0), 1);
  assert.equal(TAG(CASES.findIndex((c) => c.special === 272)), TAG(CASES.findIndex((c) => c.special === 271)) + 3);
  assert.ok(buildSpecialsWad().length > 0 && UZDOOM_CHAIN.includes("puke 1"));
  assert.ok(buildSpecialsWad().includes(Buffer.from("animateddoor SPCDOOR1")) && /pic SPCDOOR4/.test(ANIMDEFS));
});

test("a stair's steps face it and the next step, a stop case has a stopper barrel, and only crushers are frozen", () => {
  const m = buildSpecialsMap();
  const sync = TAG(CASES.findIndex((c) => c.special === 271));
  assert.ok(m.lines.some((l) => m.sides[l.sidefront].sector === sync && m.sides[l.sideback].sector === sync + 1));
  const stops = CASES.filter((c) => c.start).length;
  assert.equal(m.things.filter((t) => t.id === STOPPER_TID).length, stops);
  assert.equal(m.things.filter((t) => t.id === AFTER_TID).length, CASES.filter((c) => c.after).length);
  assert.ok(buildScript().includes(AFTER_TID));
  assert.equal(m.things.filter((t) => t.id === PROBE.tid).length, 1);
  // [Doruk-Aksoy] The animated door's own sides carry its texture on top, where Door_Animated looks for it.
  const door = TAG(CASES.findIndex((c) => c.special === 274));
  assert.ok(m.lines.some((l) => m.sides[l.sidefront].sector === door && m.sides[l.sidefront].texturetop === "SPCDOOR1"));
  const freeze = buildFreezeScript();
  assert.equal(freeze.filter((w) => w === 44).length, CASES.filter((c) => c.cycles).length);
  assert.equal(freeze.at(-1), PCD.TERMINATE);
});

test("the heights and the probe's health are read back and held to UZDoom's", () => {
  const fx = (v) => v * 65536;
  const log = `heights ${UZDOOM_HEIGHTS.flat().map(fx).join(" ")} health ${UZDOOM_HEALTH}`;
  assert.deepEqual(parseHeights(log), UZDOOM_HEIGHTS);
  assert.deepEqual(judgeHeights(parseHeights(log)), []);
  assert.equal(parseHealth(log), UZDOOM_HEALTH);
  assert.deepEqual(judgeHealth(parseHealth(log)), []);
  assert.equal(parseHeights("nothing"), null);
  assert.equal(parseHealth("nothing"), null);
  assert.match(judgeHealth(null).join(), /has no health, not UZDoom's 480/);
  assert.match(judgeHealth(1000).join(), /has 1000 health/);
  assert.match(judgeHeights(null).join(), /logged no heights/);
  assert.match(judgeHeights([[1, 2]], null).join(), /no UZDoom reference/);
  const moved = UZDOOM_HEIGHTS.map((h) => h.slice());
  moved[3] = [128, 128];
  moved[17] = [0, 128];
  const faults = judgeHeights(moved).join();
  assert.match(faults, /Floor_RaiseToCeiling \(259\) left floor 128 ceiling 128, not UZDoom's 112 128/);
  assert.match(faults, /Stairs_BuildUpDoomSync \(271\) step 2 left floor 0 ceiling 128, not UZDoom's 26.5 128/);
});

test("the netgame: the server's logged heights held to UZDoom's, then each machine's sectors at rest against the server's, a late joiner included", async () => {
  const { STARTS, REST_TICS, heightsOf, judgeMachine, judgeNetplay, buildNetSpecialsWad } = await import("../scenarios/netlinespecials.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(REST_TICS > 150);
  assert.ok(buildNetSpecialsWad().length > buildSpecialsWad().length);
  const rows = (heights) => [{ i: 0, floor: 0, ceiling: 256 }, ...heights.map(([floor, ceiling], k) => ({ i: k + 1, floor, ceiling }))];
  assert.deepEqual(heightsOf(rows(UZDOOM_HEIGHTS)), UZDOOM_HEIGHTS);
  assert.deepEqual(heightsOf(null), READS.map(() => null));
  assert.deepEqual(judgeMachine(UZDOOM_HEIGHTS, UZDOOM_HEIGHTS), []);
  assert.match(judgeMachine(READS.map(() => null), UZDOOM_HEIGHTS).join(), /Floor_LowerToHighestEE \(256\) holds nothing, not 0 224/);
  // [Doruk-Aksoy] Only the crusher stopped between units may sit on the whole unit below; any other read must match exactly.
  const slow = READS.findIndex((r) => r.c.clientsWhole);   // [Doruk-Aksoy] the first of the crushers stopped between units
  const fractional = UZDOOM_HEIGHTS.map((h) => h.slice());
  fractional[slow] = [0, 94.875];
  const whole = fractional.map((h) => h.slice());
  whole[slow] = [0, 94];
  assert.deepEqual(judgeMachine(whole, fractional), []);
  // [Doruk-Aksoy] A local-only read (past the legacy wire's 32-bit heights) is the server's alone; the case's own sector is still read k + 1.
  const far = READS.findIndex((r) => r.c.localOnly);
  const wrapped = UZDOOM_HEIGHTS.map((h) => h.slice());
  wrapped[far] = [0, -25536];
  assert.deepEqual(judgeMachine(wrapped, UZDOOM_HEIGHTS), []);
  const m = buildSpecialsMap();
  assert.equal(m.sectors[far + 1].id, TAG(READS[far].i));
  whole[slow] = [0, 93];
  assert.match(judgeMachine(whole, fractional).join(), /slow, on a pillar \(284\) holds 0 93, not 0 94.875/);
  const sync = READS.findIndex((r) => r.c.special === 271);
  const off = fractional.map((h) => h.slice());
  off[sync] = [Math.floor(fractional[sync][0]), fractional[sync][1]];
  assert.match(judgeMachine(off, fractional).join(), /Stairs_BuildUpDoomSync \(271\) step 1 holds 13 128, not 13.25 128/);
  const member = (role, heights) => ({ role, c: { rpc: async () => ({ sectors: rows(heights) }) } });
  const goodLog = `heights ${UZDOOM_HEIGHTS.flat().map((v) => v * 65536).join(" ")} health ${UZDOOM_HEALTH}`;
  const sent = [];
  const deps = (log) => ({ exec: async (c, t) => { sent.push(t); return t === "puke 1" ? log : ""; }, waitTics: async () => {}, join: async () => member("latejoin", UZDOOM_HEIGHTS) });
  const good = await judgeNetplay({ server: member("server", UZDOOM_HEIGHTS), clients: [member("player", UZDOOM_HEIGHTS)] }, "MAP01 lan", {}, deps(goodLog));
  assert.equal(good.failed, 0, good.line);
  assert.deepEqual(sent, ["puke 1", "puke 2"]);
  const stale = UZDOOM_HEIGHTS.map((h) => h.slice());
  stale[0] = [96, 224];
  const bad = await judgeNetplay({ server: member("server", UZDOOM_HEIGHTS), clients: [member("player", UZDOOM_HEIGHTS)] }, "MAP01 lan", {},
    { ...deps(goodLog), join: async () => member("latejoin", stale) });
  assert.match(bad.line, /the late joiner: Floor_LowerToHighestEE \(256\) holds 96 224, not 0 224/);
  const unlogged = await judgeNetplay({ server: member("server", UZDOOM_HEIGHTS), clients: [] }, "MAP01 lan", {}, deps(""));
  assert.match(unlogged.line, /the server: script 1 logged no heights/);
});

test("a linked case's sector stands on its own floor and the OPEN script links its ceiling to the case's", () => {
  const i = CASES.findIndex((c) => c.linkedFloor !== undefined);
  assert.ok(i >= 0);
  const m = buildSpecialsMap();
  const linked = m.sectors.findIndex((sec) => sec.id === LINKED_TAG(i));
  assert.ok(linked > 0);
  assert.ok(m.lines.some((l) => m.sides[l.sidefront].sector === linked));
  assert.equal(m.sectors[linked].heightfloor, CASES[i].linkedFloor);
  const link = buildLinkScript();
  assert.deepEqual(link.slice(0, 10), [PCD.PUSHNUMBER, TAG(i), PCD.PUSHNUMBER, LINKED_TAG(i), PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 2, PCD.LSPEC1 + 3, 51]);
  assert.ok(link.every(Number.isInteger));
  assert.equal(link.at(-1), PCD.TERMINATE);
});
