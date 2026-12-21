// [Doruk-Aksoy] The Actor-method scenario and the marker-check harness it shares with decorateuzdoom.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { CHECKS, KIT_HOLDS, MF, NOOP_CALLS, SECRETS_SCRIPT, buildDecorate, buildMap, checkSpot, checksFor, judgeHeld, judgeLevel, judgeRows, judgeSpawned, onlineChecks, runInUzdoom,
  ROOM_SIZE, FIRST_NUM } from "../scenarios/decoratemethods.mjs";
import { PCD } from "../src/acs.mjs";
import { actorDef, checkActor, checksDecorate, judgeMarkers, judgeLogVerdicts, verdictLine, endsSequence } from "../src/decoratechecks.mjs";

test("every method check has its actor, both markers, something spawning each, and a doomednum the map places", () => {
  const decorate = buildDecorate();
  const map = buildMap();
  CHECKS.forEach((c, i) => {
    assert.match(decorate, new RegExp(`actor ZxChk_${c.id} ${FIRST_NUM + i}\\n`), c.id);
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxPass_${c.id}"`), c.id);
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxFail_${c.id}"`), c.id);
    assert.ok(map.things.some((t) => t.type === FIRST_NUM + i), `${c.id} is placed`);
    const { x, y } = checkSpot(i);
    assert.ok(x > 0 && x < ROOM_SIZE && y > 0 && y < ROOM_SIZE - 64, `${x},${y}`);
  });
  assert.equal(new Set(CHECKS.map((c) => c.id)).size, CHECKS.length);
  const names = [...decorate.matchAll(/^actor (\S+)/gm)].map((m) => m[1]);
  assert.deepEqual(names.filter((n, i) => names.indexOf(n) !== i), [], "no class twice");
});

test("UZDoom's pk3 leaves out the checks of ours alone, and a netgame those a server cannot pass", () => {
  const ours = CHECKS.filter((c) => c.fua);
  assert.ok(ours.length > 0);
  const uz = buildDecorate(false), map = buildMap(false);
  for (const c of ours) {
    assert.doesNotMatch(uz, new RegExp(`actor ZxChk_${c.id} `), c.id);
    assert.ok(!map.things.some((t) => t.type === FIRST_NUM + CHECKS.indexOf(c)), `${c.id} not placed`);
  }
  assert.equal(checksFor(false).length, CHECKS.length - ours.length);
  assert.ok(onlineChecks().length < CHECKS.length && onlineChecks().every((c) => c.online !== false));
});

test("a check actor settles, runs its states, and falls into Failed unless its last line ends the sequence", () => {
  const c = { id: "x", what: "x", states: ["TNT1 A 0"], props: ["Health 5"], vars: ["var int user_n;"] };
  const text = checkActor(c, 7);
  assert.match(text, /^actor ZxChk_x 7\n/);
  assert.match(text, /\tvar int user_n;\n\t\+NOGRAVITY\n\tHealth 5\n/);
  assert.match(text, /\t\tTNT1 A 2\n\t\tTNT1 A 0\n\t\tGoto Failed\n\tPassed:\n/);
  const ended = checkActor({ ...c, states: ["Stop"] }, null, { className: "Other", verdictBy: true });
  assert.match(ended, /^actor Other\n/);
  assert.doesNotMatch(ended, /Goto Failed|Passed:/);
  assert.match(ended, /\tFailed:\n/);
  assert.ok(endsSequence("Goto Passed") && endsSequence("Loop") && !endsSequence("TNT1 A 0"));
  assert.equal(checksDecorate([c], () => 1), actorDef("ZxPass_x", ["+NOGRAVITY", "+NOINTERACTION"]) + actorDef("ZxFail_x", ["+NOGRAVITY", "+NOINTERACTION"]) + checkActor(c, 1));
});

test("the judges read markers and logged verdicts, a missing one being a fault", () => {
  const checks = [{ id: "a", what: "A" }, { id: "b", what: "B" }, { id: "c", what: "C" }];
  assert.deepEqual(judgeMarkers([{ c: "ZxPass_a" }, { c: "ZxFail_b" }, { c: "ZxPass_b" }], checks), ["b (B) failed", "c (C) left no marker"]);
  assert.deepEqual(judgeLogVerdicts("zxcheck a pass\nzxcheck b fail\n", checks), ["b (B) failed", "c (C) logged nothing"]);
  assert.equal(verdictLine("L", [], "fine"), "PASS L: fine");
  assert.equal(verdictLine("L", ["x", "y"], "fine"), "FAIL L: x; y");
});

test("UZDoom's side runs the pk3 on MAP01 and passes only when every check logs a pass", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoratemethods-test-"));
  let asked = null;
  const pass = runInUzdoom({ dir, run: (o) => { asked = o; return checksFor(false).map((c) => `zxcheck ${c.id} pass`).join("\n"); } });
  assert.equal(pass.failed, 0);
  assert.equal(pass.line, `PASS uzdoom: ${checksFor(false).length} method checks pass in UZDoom`);
  assert.equal(asked.map, "MAP01");
  assert.ok(fs.existsSync(asked.pk3));
  assert.match(asked.chain, /quit$/);
  const fail = runInUzdoom({ dir, run: () => `zxcheck ${CHECKS[0].id} fail` });
  assert.equal(fail.failed, 1);
  assert.match(fail.line, new RegExp(`^FAIL uzdoom: ${CHECKS[0].id} \\(`));
  fs.rmSync(dir, { recursive: true, force: true });
});

test("the kit's judge wants each item at its amount and the dust gone from a client's printinv", () => {
  const listing = (rows) => rows.map(([n, held], i) => `${n} #${i + 7} (${held})`).join("\n") + "\n";
  assert.deepEqual(judgeHeld(listing([["Clip", "50/200"], ...KIT_HOLDS])), []);
  assert.deepEqual(judgeHeld(listing(KIT_HOLDS.slice(1))), [`${KIT_HOLDS[0][0]} missing, not ${KIT_HOLDS[0][1]}`]);
  const wrong = KIT_HOLDS.map(([n, held], i) => [n, i === 2 ? "3/50" : held]);
  assert.deepEqual(judgeHeld(listing([...wrong, ["ZxMDust", "2/5"]])), [`${KIT_HOLDS[2][0]} 3/50, not ${KIT_HOLDS[2][1]}`, "ZxMDust 2/5, not removed"]);
});

test("the noops check calls every method the engine lists as doing nothing, each once", () => {
  const src = fs.readFileSync(new URL("../../../src/zandronum/src/features/decorate-methods/computation/methodnoops_compute.cpp", import.meta.url), "utf8");
  const declared = [...src.matchAll(/^\t"[^"(]*?(\w+)\(/gm)].map((m) => m[1]);
  const called = NOOP_CALLS.map((c) => c.match(/^\w+/)[0]);
  assert.equal(declared.length, 67);
  assert.deepEqual([...called].sort(), [...declared].sort());
  const states = CHECKS.find((c) => c.id === "noops").states;
  for (const call of NOOP_CALLS) assert.ok(states.includes(`TNT1 A 0 ${call}`), call);
});

test("the row judge wants each check's row as it says, a client's like the server's in the fields it names, and lost classes gone", () => {
  const checks = [{ id: "z", what: "z 48", row: (r) => r.z === 48, same: ["z"] }, { id: "k", what: "no COUNTKILL", same: ["fl"], bits: { fl: MF.COUNTKILL } },
    { id: "d", what: "gone", gone: ["ZxMDoomed"] }, { id: "m", what: "markers only" }];
  const server = [{ c: "ZxChk_z", z: 48 }, { c: "ZxChk_k", fl: 0x10 }];
  assert.deepEqual(judgeRows(server, checks), []);
  assert.deepEqual(judgeRows([{ c: "ZxChk_z", z: 40 }, { c: "ZxChk_k", fl: 0 }, { c: "ZxMDoomed" }], checks),
    ["z: row unlike z 48 (z 40)", "d: ZxMDoomed still held"]);
  assert.deepEqual(judgeRows([{ c: "ZxChk_z", z: 48 }, { c: "ZxChk_k", fl: 0x18 }], checks, server), [], "bits outside COUNTKILL may differ");
  assert.deepEqual(judgeRows([{ c: "ZxChk_z", z: 48 }, { c: "ZxChk_k", fl: MF.COUNTKILL }], checks, server), [`k: unlike the server's (fl ${MF.COUNTKILL}, server 16)`]);
  assert.deepEqual(judgeRows([{ c: "ZxChk_k", fl: 0 }], checks, server), ["z: no row"]);
  assert.deepEqual(judgeRows([{ c: "ZxChk_z", z: 48 }, { c: "ZxChk_k", fl: 0 }], checks, [{ c: "ZxChk_z", z: 48 }]), ["k: unlike the server's"]);
});

test("PR 4's checks each judge their own row or marker, and the noops check no longer calls them", () => {
  const ids = ["zmove", "velocity", "tid", "tag", "shade", "setdamage", "restorestyle", "bounce", "counters", "statelabel", "idle", "revive", "floorclip", "pain",
    "unmorph", "undomorph", "floorqueries", "destroy"];
  for (const id of ids) assert.ok(CHECKS.some((c) => c.id === id && !c.fua), id);
  const noops = CHECKS.find((c) => c.id === "noops").states.join("\n");
  for (const name of ["AddZ", "SetStateLabel", "CheckBossDeath", "Destroy", "Thrust"]) assert.doesNotMatch(noops, new RegExp(`\\b${name}\\(`), name);
});

test("the spawn judge counts each held class by side, wants its rows as it says, and a client's named fields as the server's", () => {
  const checks = [{ id: "s", what: "at origin", held: [{ cls: "ZxMSpawnee", n: 1, row: (r) => r.x === 0 }] },
    { id: "l", what: "local", held: [{ cls: "ZxMLocal", n: { offline: 1, server: 0, client: 1 } }] },
    { id: "b", what: "bolt", held: [{ cls: /^ZxMBolt[AB]$/, n: 1, same: ["vx"] }] }];
  const server = [{ c: "ZxMSpawnee", x: 0 }, { c: "ZxMBoltA", vx: 2 }];
  assert.deepEqual(judgeSpawned(server, checks, "server"), []);
  assert.deepEqual(judgeSpawned([...server, { c: "ZxMLocal" }], checks, "client", server), []);
  assert.deepEqual(judgeSpawned([{ c: "ZxMSpawnee", x: 5 }, { c: "ZxMLocal" }, { c: "ZxMBoltB", vx: 1 }], checks, "client", server),
    ["s: ZxMSpawnee unlike at origin", "b: ZxMBoltB unlike the server's (vx 1, server 2)"]);
  assert.deepEqual(judgeSpawned([{ c: "ZxMLocal" }], checks, "server"), ["s: 0 ZxMSpawnee, not 1", "l: 1 ZxMLocal, not 0", "b: 0 /^ZxMBolt[AB]$/, not 1"]);
  assert.deepEqual(judgeSpawned([...server, { c: "ZxMLocal" }], checks, "client", []), [], "a server holding none leaves the fields unjudged");
});

test("the level judge reads sim.tic and wants sparks near a sparks check on the sides that draw them", () => {
  const sparks = CHECKS.find((c) => c.sparks), secret = CHECKS.find((c) => c.level);
  const at = checkSpot(CHECKS.indexOf(sparks));
  const near = [{ x: at.x + 10, y: at.y - 20 }], far = [{ x: at.x + 300, y: at.y }];
  assert.deepEqual(judgeLevel({ foundsecrets: 1 }, near, CHECKS, "client"), []);
  assert.deepEqual(judgeLevel({ foundsecrets: 1 }, far, CHECKS, "server"), []);
  assert.deepEqual(judgeLevel({ foundsecrets: 0 }, far, CHECKS, "offline"), [`${sparks.id}: 0 sparks near it, some wanted`, `${secret.id}: sim.tic unlike ${secret.what}`]);
  assert.deepEqual(judgeLevel(null, near, CHECKS, "server"), [`${sparks.id}: 1 sparks near it, none wanted`, `${secret.id}: sim.tic unlike ${secret.what}`]);
});

test("PR 5's checks are UZDoom's too, the map placing their pool and client-side things, the noops check no longer calling them", () => {
  const ids = ["spawn", "clientside", "missiles", "missilespawn", "dirt", "splash", "effects", "secret"];
  for (const id of ids) assert.ok(CHECKS.some((c) => c.id === id && !c.fua), id);
  const map = buildMap(false);
  for (const c of CHECKS.filter((k) => k.place)) for (const p of c.place) assert.ok(map.things.some((t) => t.type === p.num), `${c.id} places ${p.cls}`);
  assert.ok(map.sectors.some((s) => s.texturefloor === "FWATER1"), "the splash check's pool");
  assert.equal(SECRETS_SCRIPT.code.at(-1), PCD.TERMINATE);
  const noops = CHECKS.find((c) => c.id === "noops").states.join("\n");
  for (const name of ["Spawn", "SpawnMissileAngle", "SpawnDirt", "HitFloor", "GiveSecret", "ACS_ScriptCall"]) assert.doesNotMatch(noops, new RegExp(`\\b${name}\\b`), name);
});
