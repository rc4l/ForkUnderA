// [Doruk-Aksoy] The weapon-parameter scenario: its weapons and items, the inventory count it reads, and its reading of UZDoom's log.
import { test } from "node:test";
import assert from "node:assert/strict";
import { DECORATE, STEPS, GIVES, giveScript, behavior, buildMap, count, stepFault, uzdoomChain, judgeUzdoomLog, runInUzdoom } from "../scenarios/decorateweapons.mjs";

test("every class a step gives or counts is defined, and the bag stands before the player", () => {
  for (const cls of [...GIVES, "ZxReAmmo", "ZxReKept", "ZxBestReady", "ZxPunchBag"])
    assert.match(DECORATE, new RegExp(`actor ${cls}\\b`), cls);
  assert.doesNotMatch(DECORATE, /^\t(Fail|Pass):$/m);
  const [player, bag, ...others] = buildMap().things;
  assert.deepEqual(others.map((t) => t.type), [2, 3, 4], "joiners start elsewhere");
  assert.ok(others.every((t) => Math.hypot(t.x - player.x, t.y - player.y) > 128));
  assert.equal(player.type, 1);
  assert.equal(bag.x, player.x);
  assert.ok(bag.y - player.y > 32 && bag.y - player.y < 64, "within a punch");
});

test("count reads an item's amount from either engine's listing, and 0 when it is missing", () => {
  const listing = "Fist #12 (1/1)\nBasicArmor #40 (20/200)\nZxReKept #41 (1/10)\n";
  assert.equal(count(listing, "BasicArmor"), 20);
  assert.equal(count(listing, "ZxReKept"), 1);
  assert.equal(count(listing, "ZxBestReady"), 0);
  assert.equal(count(undefined, "Fist"), 0);
});

test("each step's expectation holds on a listing that has its mark and fails on one without", () => {
  const marks = { punchsteal: "BasicArmor #1 (20/200)", refirekeep: "ZxReKept #2 (1/10)", selectbest: "ZxBestReady #3 (7/1000)" };
  for (const s of STEPS) {
    assert.equal(stepFault(s, marks[s.id]), null, s.id);
    assert.match(stepFault(s, "Fist #9 (1/1)"), new RegExp(`^${s.id} \\(.*; ${s.mark} 0\\)$`), s.id);
  }
  assert.match(stepFault(STEPS[0], "BasicArmor #1 (40/200)"), /BasicArmor 40\)$/, "twice the drain is a fault");
});

test("UZDoom's chain plays every step, names each listing, and quits", () => {
  const chain = uzdoomChain();
  assert.match(chain, /^neverswitchonpickup 1;wait 35;puke 1;/, "the first give waits for the map");
  for (const s of STEPS) assert.ok(chain.includes(`echo zxstep ${s.id};printinv`), s.id);
  assert.match(chain, /;quit$/);
  assert.deepEqual(chain.split(" ").filter((word) => /^[+-]/.test(word)), [], "a word the command line splits off must not start an option");
});

test("the UZDoom log judge reads each step's listing and names a missing or failed one", () => {
  const good = "zxstep punchsteal\nBasicArmor #1 (20/200)\nzxstep refirekeep\nZxReKept #2 (1/10)\nzxstep selectbest\nZxBestReady #3 (4/1000)\n";
  assert.deepEqual(judgeUzdoomLog(good), []);
  const faults = judgeUzdoomLog("zxstep punchsteal\nFist #1 (1/1)\nzxstep refirekeep\nZxReKept #2 (1/10)\n");
  assert.equal(faults.length, 2);
  assert.match(faults[0], /^punchsteal \(/);
  assert.equal(faults[1], "selectbest printed nothing");
});

test("runInUzdoom writes the pk3 it hands UZDoom and judges the log it returns", () => {
  let seen = null;
  const r = runInUzdoom({ run: (o) => { seen = o; return "zxstep punchsteal\nBasicArmor #1 (20/200)\n"; } });
  assert.match(seen.chain, /zxstep selectbest/);
  assert.equal(r.failed, 1);
  assert.match(r.line, /^FAIL uzdoom: refirekeep printed nothing; selectbest printed nothing$/);
});

test("each step gives its weapons by pukeing their NET script, whose string is the class", () => {
  const lump = behavior();
  for (const cls of GIVES) assert.ok(lump.includes(Buffer.from(`${cls}\0`, "latin1")), cls);
  assert.equal(giveScript("ZxStealFist"), 1);
  assert.equal(giveScript("ZxSelBest"), GIVES.length);
  assert.ok(STEPS.every((s) => s.play[0].startsWith("puke ")));
  assert.ok(!STEPS.some((s) => s.play.some((cmd) => cmd.startsWith("give "))));
});
