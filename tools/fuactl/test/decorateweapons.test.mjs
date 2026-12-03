// [Doruk-Aksoy] The weapon-parameter scenario: its weapons and items, the inventory count it reads, and its reading of UZDoom's log.
import { test } from "node:test";
import assert from "node:assert/strict";
import { DECORATE, STEPS, GIVES, giveScript, behavior, buildMap, count, stepFault, camFault, observerFaults, uzdoomChain, judgeUzdoomLog, runInUzdoom } from "../scenarios/decorateweapons.mjs";

// [Doruk-Aksoy] The steps an inventory listing judges, which UZDoom's log judges too; the rest are judged by the view.
const LISTED = STEPS.filter((s) => !s.cam);

test("every class a step gives or counts is defined, and the bag stands before the player", () => {
  for (const cls of [...GIVES, "ZxReAmmo", "ZxReKept", "ZxBestReady", "ZxSetTok", "ZxPigGun", "ZxPigPlayer", "ZxPunchBag", "ZxRailPost", "ZxRailHit", "ZxRailPuff"])
    assert.match(DECORATE, new RegExp(`actor ${cls}\\b`), cls);
  assert.doesNotMatch(DECORATE, /^\t(Fail|Pass):$/m);
  const [player, bag, ...rest] = buildMap().things;
  const posts = rest.filter((t) => t.type === 31901), others = rest.filter((t) => t.type !== 31901);
  assert.equal(posts.length, 2);
  assert.ok(posts.every((t) => t.x === bag.x && t.y > bag.y), "the posts stand behind the bag in the rail's line");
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
  const marks = { punchsteal: "BasicArmor #1 (20/200)", refirekeep: "ZxReKept #2 (1/10)", selectbest: "ZxBestReady #3 (7/1000)",
    setinvraise: "ZxSetTok #4 (8/10)", setinvtake: "ZxSetTok #4 (2/10)", userstate: "ZxUserMark #5 (1/100)", raillimit: "ZxRailHit #7 (2/10)", bulletmissile: "ZxBulletMark #8 (1/10)", morphplayer: "ZxPigGun #6 (1/1)" };
  for (const s of LISTED) {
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
  const good = "zxstep punchsteal\nBasicArmor #1 (20/200)\nzxstep refirekeep\nZxReKept #2 (1/10)\nzxstep selectbest\nZxBestReady #3 (4/1000)\n"
    + "zxstep setinvraise\nZxSetTok #4 (8/10)\nzxstep setinvtake\nZxSetTok #4 (2/10)\nzxstep userstate\nZxUserMark #5 (1/100)\nzxstep raillimit\nZxRailHit #7 (2/10)\nzxstep bulletmissile\nZxBulletMark #8 (1/10)\nzxstep morphplayer\nZxPigGun #6 (1/1)\n";
  assert.deepEqual(judgeUzdoomLog(good), []);
  const faults = judgeUzdoomLog("zxstep punchsteal\nFist #1 (1/1)\nzxstep refirekeep\nZxReKept #2 (1/10)\n");
  assert.equal(faults.length, LISTED.length - 1);
  assert.match(faults[0], /^punchsteal \(/);
  assert.deepEqual(faults.slice(1), LISTED.slice(2).map((s) => `${s.id} printed nothing`));
});

test("runInUzdoom writes the pk3 it hands UZDoom and judges the log it returns", () => {
  let seen = null;
  const r = runInUzdoom({ run: (o) => { seen = o; return "zxstep punchsteal\nBasicArmor #1 (20/200)\n"; } });
  assert.match(seen.chain, /zxstep selectbest/);
  assert.equal(r.failed, 1);
  assert.equal(r.line, `FAIL uzdoom: ${LISTED.slice(1).map((s) => `${s.id} printed nothing`).join("; ")}`);
});

test("each step gives its weapons by pukeing their NET script, whose string is the class", () => {
  const lump = behavior();
  for (const cls of GIVES) assert.ok(lump.includes(Buffer.from(`${cls}\0`, "latin1")), cls);
  assert.equal(giveScript("ZxStealFist"), 1);
  assert.equal(giveScript("ZxGrinner"), GIVES.length);
  assert.match(DECORATE, /A_RailAttack\(10, 0, false, "", "", RGF_SILENT, 0, "ZxRailPuff", 0, 0, 0, 0, 1\.0, 1\.0, "None", 0, 90, 2\)/, "a limit of 2");
  assert.match(DECORATE, /A_FireBullets\(0, 0, 1, 0, "ZxBulletPuff", FBF_NORANDOM\|FBF_PUFFTRACER, 0, "ZxBulletMissile", 32, 8\)/, "a missile 8 to the right");
  assert.match(DECORATE, new RegExp(`User2:\\n\\t\\tPISG A 0 ACS_Execute\\(${giveScript("ZxUserMark")}, 0\\)`), "the user state marks through the server's script");
  assert.match(DECORATE, /A_WeaponReady\(WRF_ALLOWUSER2\)/);
  assert.ok(STEPS.every((s) => s.play[0].startsWith("puke ") || s.play.every((cmd) => cmd.startsWith("wait "))), "a step gives its item, or waits on the one before");
  assert.ok(!STEPS.some((s) => s.play.some((cmd) => cmd.startsWith("give "))));
});

test("each view-judged step passes on its reading and names what it read otherwise", () => {
  const good = { weaponoffset: { wsx: 15, wsy: 42 }, blendfadein: { blendA: 0.25 }, blendclears: { blendA: 0 }, mugshot: { mugshot: "Grin" } };
  const bad = { weaponoffset: { wsx: 0, wsy: 32 }, blendfadein: { blendA: 0 }, blendclears: { blendA: 0.5 }, mugshot: { mugshot: "" } };
  const viewed = STEPS.filter((s) => s.cam);
  assert.deepEqual(viewed.map((s) => s.id), Object.keys(good));
  for (const s of viewed) {
    assert.equal(camFault(s, good[s.id]), null, s.id);
    assert.match(camFault(s, bad[s.id]), new RegExp(`^${s.id} \(.*; .+\)$`), s.id);
  }
  assert.match(camFault(viewed[0], bad.weaponoffset), /0,32\)$/);
  assert.ok(!judgeUzdoomLog("").some((f) => viewed.some((s) => f.startsWith(s.id))), "UZDoom's log cannot show a view");
});

test("an observer whose mugshot the player's item set is a fault, and one with its own, or none read, is not", async () => {
  assert.deepEqual(await observerFaults({ rpc: async () => ({ mugshot: "" }) }), []);
  assert.deepEqual(await observerFaults({ rpc: async () => { throw new Error("no pawn"); } }), []);
  assert.match((await observerFaults({ rpc: async () => ({ mugshot: "Grin" }) }))[0], /^observer's mugshot "Grin"/);
});
