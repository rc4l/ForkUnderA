// [Doruk-Aksoy] The weapon-parameter scenario: its weapons and items, the inventory count it reads, and its reading of UZDoom's log.
import { test } from "node:test";
import assert from "node:assert/strict";
import { DECORATE, STEPS, GIVES, GO_TID, POOL, CLIMB_Z, giveScript, behavior, buildMap, buildDecorateWeaponsPk3, count, listed, stepFault, camFault, heardFault, judgeStep,
  observerFaults, uzdoomChain, judgeUzdoomLog, runInUzdoom, turnedFrom, steadyUntilGone } from "../scenarios/decorateweapons.mjs";
import { CONFIGS } from "../scenarios/decorateweapons.mjs";

// [Kaori-Chani] Level 3 too, where the CameraFOV step's camera reaches the client only as a mirror.
test("the configs run lan, level 2 and level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["lan", "snap", "snap3"]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 2);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] The steps an inventory listing judges, which UZDoom's log judges too; the rest are judged by the view or the sounds playing.
const LISTED = STEPS.filter(listed);

test("every class a step gives or counts is defined, and the bag stands before the player", () => {
  for (const cls of [...GIVES, "ZxReAmmo", "ZxReKept", "ZxBestReady", "ZxSetTok", "ZxPigGun", "ZxPigPlayer", "ZxPunchBag", "ZxRailPost", "ZxRailHit", "ZxRailPuff",
    "ZxFreezeA", "ZxBlinkPower", "ZxGlowPower", "ZxDeadUp", "ZxNumbUp", "ZxPlayer", "ZxClimbMark", "ZxPushee", "ZxFireMirror", "ZxMirrorMark", "ZxMirrorDummy",
    "ZxDropAmmo", "ZxAmmoDropper"])
    assert.match(DECORATE, new RegExp(`actor ${cls}\\b`), cls);
  assert.doesNotMatch(DECORATE, /^\t(Fail|Pass):$/m);
  const [player, bag, ...rest] = buildMap().things;
  const posts = rest.filter((t) => t.type === 31901), dest = rest.filter((t) => t.type === 14 && t.id === 77), others = rest.filter((t) => [2, 3, 4].includes(t.type));
  assert.equal(posts.length, 2);
  assert.ok(dest.length === 1 && [bag, ...posts, ...others].every((t) => Math.hypot(t.x - dest[0].x, t.y - dest[0].y) > 64), "the teleport destination stands clear");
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
    setinvraise: "ZxSetTok #4 (8/10)", setinvtake: "ZxSetTok #4 (2/10)", userstate: "ZxUserMark #5 (1/100)", raillimit: "ZxRailHit #7 (2/10)", bulletmissile: "ZxBulletMark #8 (1/10)",
    telefreeze: "ZxFreezeA #10 (19/100)", telenofreeze: "ZxFreezeB #11 (1/100)", deathready: "ZxDeadUp #12 (10/10)", deathinput: "ZxDeadUser #13 (1/10)",
    numbready: "ZxNumbUp #14 (10/10)", morphplayer: "ZxPigGun #6 (1/1)", morphfreeze: "ZxFreezeC #15 (8/100)", reflecttype: "ZxMirrorMark #17 (1/10)",
    dropammo: "ZxDropAmmo #18 (10/100)", dropkeep: "ZxKeepAmmo #21 (10/100)", railgunofs: "ZxRailOfsHit #24 (3/10)", raisespeed: "ZxRaiseTic #22 (8/100)",
    lowerspeed: "ZxLowerTic #23 (8/100)", waterclimb: "ZxClimbMark #19 (1/1)", sawpuffz: "ZxSawMark #20 (1/10)", morphkeeparmor: "BasicArmor #1 (100/200)" };
  // [Doruk-Aksoy] The one step that passes on a missing mark, a dead holder's unread button, fails on its mark instead.
  const absentOk = ["numbinput", "morphinvuln"];
  for (const s of LISTED.filter((x) => !absentOk.includes(x.id))) {
    assert.equal(stepFault(s, marks[s.id]), null, s.id);
    assert.match(stepFault(s, "Fist #9 (1/1)"), new RegExp(`^${s.id} \\(.*; ${s.mark} 0\\)$`), s.id);
  }
  const numb = STEPS.find((s) => s.id === "numbinput");
  assert.equal(stepFault(numb, "Fist #9 (1/1)"), null);
  assert.match(stepFault(numb, "ZxNumbUser #16 (1/10)"), /ZxNumbUser 1\)$/);
  assert.match(stepFault(STEPS.find((s) => s.id === "telefreeze"), "ZxFreezeA #10 (1/100)"), /ZxFreezeA 1\)$/, "no freeze is a fault where one is due");
  assert.match(stepFault(STEPS[0], "BasicArmor #1 (40/200)"), /BasicArmor 40\)$/, "twice the drain is a fault");
  assert.match(stepFault(STEPS.find((s) => s.id === "dropammo"), "ZxDropAmmo #18 (5/100)"), /ZxDropAmmo 5\)$/, "the skill's half alone is a fault");
  assert.match(stepFault(STEPS.find((s) => s.id === "dropkeep"), "ZxKeepAmmo #21 (5/100)"), /ZxKeepAmmo 5\)$/, "the dropamount applied is a fault");
  assert.match(stepFault(STEPS.find((s) => s.id === "raisespeed"), "ZxRaiseTic #22 (16/100)"), /ZxRaiseTic 16\)$/, "the default speed is a fault");
});

test("a sound-judged step passes when its sound is listed playing and names it otherwise", () => {
  const heard = STEPS.filter((s) => s.heard);
  assert.deepEqual(heard.map((s) => s.id), ["pushsound", "puzzfail"]);
  for (const s of heard) {
    assert.equal(heardFault(s, `${s.heard} at (416.0, 64.0, 0.0), channel 4, flags 0x1001, volume 1.00, gain 0.0000\n`), null, s.id);
    assert.equal(heardFault(s, `] listsoundchannels\n${s.heard} at (0, 0, 0), channel 2`), null, "after the echoed command");
    assert.match(heardFault(s, "dsplpain at (0, 0, 0), channel 2\n"), new RegExp(`^${s.id} \\(.*; ${s.heard} not playing, only dsplpain\\)$`));
    assert.match(heardFault(s, ""), /not playing, only nothing\)$/);
    assert.match(heardFault(s, `x${s.heard} at (0, 0, 0)`), /not playing/, "only a whole name counts");
  }
  assert.ok(!judgeUzdoomLog("").some((f) => heard.some((s) => f.startsWith(s.id))), "UZDoom, run without sound, cannot list one");
});

test("judgeStep reads the view, the sounds or the inventory as the step asks", async () => {
  const asked = [];
  const c = { rpc: async (m) => { asked.push(m); return { wsx: 15, wsy: 42 }; } };
  const cmds = [];
  const exec = async (_c, cmd) => { cmds.push(cmd); return cmd === "listsoundchannels" ? "zx/push at (0, 0, 0)" : "ZxMirrorMark #1 (1/10)"; };
  assert.equal(await judgeStep(c, STEPS.find((s) => s.id === "weaponoffset"), exec), null);
  assert.deepEqual(asked, ["player.camera"]);
  assert.equal(await judgeStep(c, STEPS.find((s) => s.id === "pushsound"), exec), null);
  assert.equal(await judgeStep(c, STEPS.find((s) => s.id === "reflecttype"), exec), null);
  assert.deepEqual(cmds, ["listsoundchannels", "printinv"]);
});

test("the pool sits under the mark's edge, with the pool step's spot in it and the push step's crate east of its own", () => {
  const things = buildMap().things;
  const poolSpot = things.find((t) => t.id === GO_TID.Pool), pushSpot = things.find((t) => t.id === GO_TID.Push);
  const mark = things.find((t) => t.type === 31902), crate = things.find((t) => t.type === 31903);
  assert.ok(poolSpot.x > POOL.x0 && poolSpot.x < POOL.x1 && poolSpot.y > POOL.y0 && poolSpot.y < POOL.y1 && poolSpot.angle === 90, "in the pool facing north");
  assert.ok(mark.x === poolSpot.x && Math.abs(mark.y - POOL.y1) <= 32 && mark.height === CLIMB_Z, "over the north edge, out of a stock climb's reach");
  assert.ok(crate.y === pushSpot.y && crate.x - pushSpot.x === 64 && pushSpot.angle === 0, "the crate ahead of the push step's spot");
  const lumps = buildDecorateWeaponsPk3().toString("latin1");
  assert.match(lumps, /playerclasses = "ZxPlayer"/);
  assert.match(lumps, /zx\/push DSBOSSIT\nzx\/fail DSBRSSIT/);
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
    + "zxstep setinvraise\nZxSetTok #4 (8/10)\nzxstep setinvtake\nZxSetTok #4 (2/10)\nzxstep userstate\nZxUserMark #5 (1/100)\nzxstep raillimit\nZxRailHit #7 (2/10)\nzxstep bulletmissile\nZxBulletMark #8 (1/10)\n"
    + "zxstep sawpuffz\nZxSawMark #20 (1/10)\nzxstep morphinvuln\nFist #1 (1/1)\nzxstep morphkeeparmor\nBasicArmor #1 (100/200)\n"
    + "zxstep telefreeze\nZxFreezeA #10 (19/100)\nzxstep telenofreeze\nZxFreezeB #11 (1/100)\nzxstep reflecttype\nZxMirrorMark #17 (1/10)\nzxstep dropammo\nZxDropAmmo #18 (10/100)\n"
    + "zxstep railgunofs\nZxRailOfsHit #24 (3/10)\nzxstep dropkeep\nZxKeepAmmo #21 (10/100)\nzxstep raisespeed\nZxRaiseTic #22 (8/100)\nzxstep lowerspeed\nZxLowerTic #23 (8/100)\n"
    + "zxstep waterclimb\nZxClimbMark #19 (1/1)\nzxstep deathready\nZxDeadUp #12 (10/10)\nzxstep deathinput\nZxDeadUser #13 (1/10)\n"
    + "zxstep numbready\nZxNumbUp #14 (10/10)\nzxstep numbinput\nFist #1 (1/1)\nzxstep morphplayer\nZxPigGun #6 (1/1)\nzxstep morphfreeze\nZxFreezeC #15 (8/100)\n";
  assert.deepEqual(judgeUzdoomLog(good), []);
  const faults = judgeUzdoomLog("zxstep punchsteal\nFist #1 (1/1)\nzxstep sawpuffz\nZxSawMark #20 (1/10)\n");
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
  assert.equal(giveScript(GIVES[GIVES.length - 1]), GIVES.length);
  assert.match(DECORATE, /A_RailAttack\(10, 0, false, "", "", RGF_SILENT, 0, "ZxRailPuff", 0, 0, 0, 0, 1\.0, 1\.0, "None", 0, 90, 2\)/, "a limit of 2");
  assert.match(DECORATE, /A_FireBullets\(0, 0, 1, 0, "ZxBulletPuff", FBF_NORANDOM\|FBF_PUFFTRACER, 0, "ZxBulletMissile", 32, 8\)/, "a missile 8 to the right");
  assert.match(DECORATE, new RegExp(`User2:\\n\\t\\tPISG A 0 ACS_Execute\\(${giveScript("ZxUserMark")}, 0\\)`), "the user state marks through the server's script");
  assert.match(DECORATE, /A_WeaponReady\(WRF_ALLOWUSER2\)/);
  assert.ok(STEPS.every((s) => /^(puke |wait |\+user1;|resurrect$|-forward$|stillbob \d+$)/.test(s.play[0])), "a step gives its item, or waits, presses, lets go, sets its bob or revives after the one before");
  // [Doruk-Aksoy] A step that holds forward through its judging is followed by one that lets go first.
  STEPS.forEach((s, i) => { if (s.play.at(-2) === "+forward") assert.equal(STEPS[i + 1].play[0], "-forward", s.id); });
  assert.ok(!STEPS.some((s) => s.play.some((cmd) => cmd.startsWith("give "))));
});

test("each view-judged step passes on its reading and names what it read otherwise", () => {
  const good = { weaponoffset: { wsx: 15, wsy: 42 }, blendfadein: { blendA: 0.25 }, blendclears: { blendA: 0 }, mugshot: { mugshot: "Grin" },
    powerblinks: [{ invBlendA: 63 }, { invBlendA: 0 }], noscreenblink: Array.from({ length: 12 }, () => ({ invBlendA: 63 })),
    camerafov: { viewFov: 45 }, camerafovback: { viewFov: 90 }, viewbob: [{ viewz: 45, z: 0 }, { viewz: 41, z: 0 }],
    viewbobspeed: [{ viewz: 41, z: 0, y: 100 }, { viewz: 41, z: 0, y: 150 }], flybob: [{ z: 60 }, { z: 60 }], lookscale: 10 };
  const bad = { weaponoffset: { wsx: 0, wsy: 32 }, blendfadein: { blendA: 0 }, blendclears: { blendA: 0.5 }, mugshot: { mugshot: "" },
    powerblinks: [{ invBlendA: 63 }, { invBlendA: 63 }], noscreenblink: [{ invBlendA: 63 }, { invBlendA: 0 }],
    camerafov: { viewFov: 90 }, camerafovback: { viewFov: 45 }, viewbob: [{ viewz: 49, z: 0 }, { viewz: 41, z: 0 }],
    viewbobspeed: [{ viewz: 43, z: 0, y: 100 }, { viewz: 41, z: 0, y: 150 }], flybob: [{ z: 60 }, { z: 61.5 }], lookscale: 20 };
  const viewed = STEPS.filter((s) => s.cam);
  assert.deepEqual(viewed.map((s) => s.id), Object.keys(good));
  for (const s of viewed) {
    assert.equal(camFault(s, good[s.id]), null, s.id);
    assert.match(camFault(s, bad[s.id]), new RegExp(`^${s.id} \(.*; .+\)$`), s.id);
  }
  assert.match(camFault(viewed[0], bad.weaponoffset), /0,32\)$/);
  assert.ok(!judgeUzdoomLog("").some((f) => viewed.some((s) => f.startsWith(s.id))), "UZDoom's log cannot show a view");
});

test("a steady glow may run out before its samples end, but never blinks and is seen long enough", () => {
  const lit = (n) => Array(n).fill(63);
  assert.ok(steadyUntilGone([...lit(20), 0, 0, 0, 0]), "an OpenGL run whose powerup ran out under its last samples");
  assert.ok(!steadyUntilGone([...lit(10), 0, ...lit(13)]), "a blink");
  assert.ok(!steadyUntilGone([...lit(11), 0, 0]), "too few lit samples to rule a blink out");
  assert.ok(!steadyUntilGone([0, 0]));
});

test("an observer whose mugshot the player's item set is a fault, and one with its own, or none read, is not", async () => {
  assert.deepEqual(await observerFaults({ rpc: async () => ({ mugshot: "" }) }), []);
  assert.deepEqual(await observerFaults({ rpc: async () => { throw new Error("no pawn"); } }), []);
  assert.match((await observerFaults({ rpc: async () => ({ mugshot: "Grin" }) }))[0], /^observer's mugshot "Grin"/);
});

test("a look's turn is read either way round and across the 0/360 seam, and the look step asks the bridge for it", async () => {
  assert.equal(turnedFrom(90, 100), 10);
  assert.equal(turnedFrom(100, 90), 10);
  assert.equal(turnedFrom(355, 5), 10);
  const step = STEPS.find((s) => s.id === "lookscale");
  assert.equal(step.look, 20);
  assert.match(DECORATE, /Weapon\.LookScale 0\.5/);
  const calls = [];
  const yaws = [90, 100];
  let gametic = 0;
  const c = { rpc: async (cmd) => { calls.push(cmd); return cmd === "player.camera" ? { yaw: yaws.shift() } : cmd === "input.look" ? {} : { gametic: (gametic += 10) }; } };
  assert.equal(await judgeStep(c, step), null);
  assert.deepEqual(calls.filter((x) => x === "player.camera" || x === "input.look"), ["player.camera", "input.look", "player.camera"]);
});
