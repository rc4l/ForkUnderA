// [Kaori-Chani] The loss run: its map and actors, the link set after the join, the configs, and the
// readers of the client's hold lines and the server's sound lines.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { SHOOTER_ED, TARGET_ED, VICTIM_ED, HUMMER_ED, SHOOTER_TID, HUMMER_TID, VICTIM_TID, HUM,
  MUTED, PING, JITTER, LOSSES, LANES, SHOOTER_X, TARGET_X, VICTIMS, HUMMER_SPOT, PLAYER_START,
  DEATH_TICS, WINDOW_TICS, DECORATE, SNDINFO, SCRIPTS, CONFIGS, buildLossMap, buildLossPk3,
  linkCvars, linkFaults, clientHolds, serverSounds, lossFaults, lossText }
  from "../scenarios/netsoundloss.mjs";

const HOLDS = "[snap] reliable holds: 3 of 1000 packets held, 450 ms in all, longest 200 ms"
  + " | held 1.5% of 30000 ms";
const HELD = "[snap] held sounds: one-shots 12 of 900 (p50 150, p95 200, max 210 ms)"
  + " | loop starts 0 of 8 (p50 0, p95 0, max 0 ms) | stops 1 of 8 (p50 100, p95 100, max 100 ms)"
  + " | volume and pitch 0 of 0 (p50 0, p95 0, max 0 ms)";
const COSMETIC = "[snap] cosmetic events: 4 received (0 blood), 4 copies (4 plain) | dropped: 0"
  + " unknown class | 0 states not found | catch-up 3 tics, 2 sounds held back | copied most: x";
const IDS = "[snap] sound ids: table matched (server 500 names, here 500) | 900 played by id,"
  + " 0 DROPPED, 0 for another map";

test("shooters face their targets down four lanes, with victims and the hummer between", () => {
  const things = buildLossMap().things;
  const of = (type) => things.filter((t) => t.type === type);
  assert.deepEqual(of(SHOOTER_ED).map((t) => [t.x, t.y, t.angle, t.id]),
    LANES.map((y) => [SHOOTER_X, y, 0, SHOOTER_TID]));
  assert.deepEqual(of(TARGET_ED).map((t) => [t.x, t.y]), LANES.map((y) => [TARGET_X, y]));
  assert.deepEqual(of(VICTIM_ED).map((t) => [t.x, t.y, t.id]),
    VICTIMS.map(([x, y], i) => [x, y, VICTIM_TID + i]));
  for (const [, y] of VICTIMS)
    assert.ok(LANES.every((l) => Math.abs(l - y) > 64), "out of the lanes");
  const [hummer] = of(HUMMER_ED);
  assert.deepEqual([hummer.x, hummer.y, hummer.id], [...HUMMER_SPOT, HUMMER_TID]);
  const [start] = of(1);
  assert.deepEqual([start.x, start.y], PLAYER_START);
  assert.equal(of(2).length, 1);
});

test("one-shots, pain, deaths, and a loop started and stopped all come from the actors", () => {
  for (const s of ['A_PlaySound("grunt/attack", CHAN_WEAPON)', "CMF_AIMDIRECTION",
    'SeeSound "imp/attack"', 'DeathSound "imp/shotx"', "PainChance 255", "A_Pain",
    'DeathSound "imp/death"', "A_Scream", `A_PlaySound("${HUM}", CHAN_BODY, 1.0, true)`,
    "A_StopSound(CHAN_BODY)"])
    assert.ok(DECORATE.includes(s), s);
  assert.equal(SNDINFO, `${HUM} zxlhum\n`);
  const text = buildLossPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "zxlhum.wav", "SNDINFO", "DECORATE"])
    assert.ok(text.includes(name), name);
});

test("the script starts the shooters and the hummer, then kills a victim every DEATH_TICS", () => {
  const [script] = SCRIPTS;
  assert.deepEqual([script.number, script.type, script.code.at(-1)],
    [1, SCRIPT.CLOSED, PCD.TERMINATE]);
  const delays = script.code.filter((w, i) => w === PCD.DELAYDIRECT
    && script.code[i + 1] === DEATH_TICS).length;
  assert.equal(delays, VICTIMS.length);
  assert.equal(script.code.filter((w) => w === SPECIAL.Thing_Damage).length, VICTIMS.length);
  assert.ok(script.code.includes(SPECIAL.Thing_Activate));
  assert.ok(DEATH_TICS * (VICTIMS.length - 1) < WINDOW_TICS, "most deaths fall in the window");
});

test("the link is 100 ms of ping and 20 of jitter, and a client off it is named", () => {
  assert.deepEqual(linkCvars(2), { fua_net_fakeping: PING, fua_net_fakejitter: JITTER,
    fua_net_fakeloss: 2 });
  const want = linkCvars(5);
  assert.deepEqual(linkFaults("c", want, { fua_net_fakeping: "100", fua_net_fakejitter: "20",
    fua_net_fakeloss: "5" }), []);
  assert.deepEqual(linkFaults("c", want, { fua_net_fakeping: "0", fua_net_fakejitter: "20",
    fua_net_fakeloss: null }),
  ["c runs fua_net_fakeping at 0, not 100", "c did not echo fua_net_fakeloss"]);
});

test("a client's hold lines are read: counts, share held, each kind, catch-up and table", () => {
  const x = clientHolds([HOLDS, HELD, COSMETIC, IDS].join("\n"));
  assert.deepEqual([x.holds, x.packets, x.heldMS, x.longestMS, x.windowMS],
    [3, 1000, 450, 200, 30000]);
  assert.equal(x.share.toFixed(1), "1.5");
  assert.deepEqual(x.sounds["one-shots"], { held: 12, parsed: 900, p50: 150, p95: 200, max: 210,
    most: 12 });
  assert.equal(x.sounds.stops.held, 1);
  assert.equal(x.catchUpHeld, 2);
  assert.equal(x.table, "matched");
  assert.equal(clientHolds(IDS), null);
  assert.equal(clientHolds(HOLDS), null);
});

test("two windows sum, the longest is the larger, and the percentiles come from the fuller", () => {
  const second = "[snap] reliable holds: 1 of 500 packets held, 90 ms in all, longest 90 ms"
    + " | held 0.0% of 1000 ms\n[snap] held sounds: one-shots 2 of 40 (p50 80, p95 90, max 90 ms)";
  const x = clientHolds([HOLDS, HELD, second].join("\n"));
  assert.deepEqual([x.holds, x.packets, x.longestMS, x.windowMS], [4, 1500, 200, 31000]);
  assert.deepEqual(x.sounds["one-shots"], { held: 14, parsed: 940, p50: 150, p95: 200, max: 210,
    most: 12 });
  assert.equal(x.table, "none");
  assert.equal(x.catchUpHeld, 0);
});

test("the server's lines are read: sent, by id and by name, DIFFER and resent", () => {
  const log = ["[snap] sound events: 950 sent (10 positional, 0 from routed cosmetics), 3 culled",
    "[snap] sound ids: 900 by id, 50 by name (0 id range, 50 channel, 0 switch off, 0 client not"
      + " matched) | clients 1 matched, 12 DIFFER (names), 0 unanswered | fua_snap_soundids 1",
    "[snap] legacy traffic (raw): reliable 5.0 kB/s = commands 4.0 + outside NetCommand 0.5 +"
      + " headers 0.5 | RESENT 0.3 kB/s (12 packets) | unreliable commands 1.0 kB/s"].join("\n");
  assert.deepEqual(serverSounds(log), { sent: 950, byId: 900, byName: 50, differ: 12, resent: 12 });
  assert.equal(serverSounds("nothing"), null);
});

test("only a missing line or nothing sent fails, and a pass names every figure", () => {
  const server = { sent: 950, byId: 900, byName: 50, differ: 0, resent: 12 };
  const c = clientHolds([HOLDS, HELD, COSMETIC, IDS].join("\n"));
  assert.deepEqual(lossFaults(server, [["p", c]]), []);
  assert.deepEqual(lossFaults(null, [["p", null]]),
    ["the server printed no sound events line", "p printed no reliable holds or held sounds line"]);
  assert.deepEqual(lossFaults({ ...server, sent: 0 }, []),
    ["the server sent no sounds in the window"]);
  const text = lossText(2, server, [["p", c, linkCvars(2)]]);
  for (const s of ["loss 2%", "resent 12 packet(s)", "at ping 100, jitter 20, loss 2",
    "3 of 1000 packets held", "held 1.5% of 30000 ms", "one-shots 12 of 900 held (p50 150, p95 200",
    "volume and pitch 0 of 0", "catch-up held 2", "table matched"])
    assert.ok(text.includes(s), s);
});

test("level 3 at 0, 2 and 5% loss, a player and an observer, the link not set at launch", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.linkLoss]), LOSSES.map((l) => [`loss${l}`, l]));
  assert.deepEqual(LOSSES, [0, 2, 5]);
  for (const c of CONFIGS) {
    assert.deepEqual([c.players, c.observers, c.clientCvars], [1, 1, MUTED]);
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
    assert.ok(!("loss" in c) && !("lag" in c) && !("jitter" in c),
      "the template sets those at launch");
  }
});
