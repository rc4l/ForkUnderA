import { test } from "node:test";
import assert from "node:assert/strict";
import { fileURLToPath } from "node:url";
import { PCD } from "../src/acs.mjs";
import { readWad, readPk3 } from "../src/udmf.mjs";
import { buildNetSyncWad, serverChanged, AFTER as SYNC_AFTER, CONFIGS as SYNC_CONFIGS } from "../scenarios/netsync.mjs";
import { buildUnlaggedHitWad, shotOffsets, judgeUnlagged, strafeAt, threadedTics, machineFaults,
  drawnLine, scriptsFor, OFFSET_BAR, ROOM, SHOOTER_X, TARGET_X, SECOND_X, STEP, STEPS, EVERY,
  TARGET, SECOND, JITTER_MS, STRAFE_AIMS, HOP, HOP_EVERY, LINE_Y, judgeBody, sidesAt, spyPresses,
  watchFaults, fastFaults, gapFaults, hungFaults, CEILING, HEIGHT, FAST, LEG,
  TURNS, WALL_FROM, WALL_RUNS, wallFaults, CONFIGS as HIT_CONFIGS }
  from "../scenarios/unlaggedhit.mjs";
import { buildNetBroadcastWad, judgeBroadcast } from "../scenarios/netbroadcast.mjs";
import { buildWadDownloadWad, judgeDownloads, CONFIGS as DL_CONFIGS } from "../scenarios/waddownload.mjs";

const lumpNames = (buf) => readWad(buf).map((l) => l.name);

test("the netgame scenarios' maps build with the scripts that change them", () => {
  assert.deepEqual(lumpNames(buildNetSyncWad()), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(lumpNames(buildUnlaggedHitWad()), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(lumpNames(buildNetBroadcastWad()), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(lumpNames(buildWadDownloadWad()), ["MAP01", "TEXTMAP", "ENDMAP"]);
  assert.deepEqual(DL_CONFIGS.map((c) => [c.players, c.downloaders]), [[0, 1], [0, 2], [0, 1], [0, 1]]);
  const text = readWad(buildUnlaggedHitWad())[1].data.toString("latin1");
  assert.equal((text.match(/type = [1234];/g) || []).length, 4, "the four players' starts");
  assert.ok(SYNC_CONFIGS.some((c) => c.loss) && SYNC_CONFIGS.some((c) => c.lag));
  assert.ok(HIT_CONFIGS.every((c) => c.serverCvars.teamdamage === 0.25 && c.players === 3
    && c.observers === 1));
  // [Kaori-Chani] Each link inline and threaded at level 3, and on the legacy commands, whose
  // jitter is only reported.
  const facts = HIT_CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy, !!c.threaded]);
  assert.deepEqual(facts, [
    ["legacylan", 0, false], ["legacyping100", 0, false], ["legacyjitter", 0, false],
    ["level2lan", 2, false], ["level2ping100", 2, false], ["level2jitter", 2, false], ["level2fast", 2, false],
    ["snap3lan", 3, false], ["snap3ping100", 3, false], ["snap3jitter", 3, false],
    ["snap3lanthreaded", 3, true], ["snap3ping100threaded", 3, true],
    ["snap3jitterthreaded", 3, true], ["legacystrafe60", 0, false], ["snap3strafe60", 3, false],
    ["snap3strafe144", 3, false], ["snap3strafe60threaded", 3, true],
    ["snap3strafe144threaded", 3, true], ["snap3serveroff", 3, false],
    ["snap3clientoff", 3, false], ["snap3jumped", 3, false], ["legacywatching", 0, false],
    ["snap3watching", 3, false], ["snap3watchingthreaded", 3, true], ["legacyfast", 0, false],
    ["snap3fast", 3, false], ["snap3fastthreaded", 3, true], ["legacywall", 0, false],
    ["snap3wall", 3, false], ["legacyturns", 0, false], ["snap3turns", 3, false],
    ["legacyturnsjitter", 0, false], ["snap3turnsjitter", 3, false],
    ["legacyhung", 0, false], ["snap3hung", 3, false], ["snap3turnsjitterthreaded", 3, true]]);
  assert.deepEqual(HIT_CONFIGS.filter((c) => c.reported).map((c) => c.name),
    ["legacyjitter", "legacystrafe60", "legacywatching", "legacyfast", "legacywall",
      "legacyturns", "legacyturnsjitter", "legacyhung"]);
  assert.ok(HIT_CONFIGS.every((c) => !!c.gaps === c.name.includes("turnsjitter")
    && (!c.gaps || (c.turns && c.jitter))));
  assert.ok(HIT_CONFIGS.every((c) => !!c.watches === c.name.includes("watching")
    && (!c.watches || c.jitter)));
  assert.deepEqual(HIT_CONFIGS.filter((c) => c.body).map((c) =>
    [c.serverCvars.sv_nounlagged, c.clientCvars.cl_unlagged, !!c.hops]),
  [[1, undefined, false], [undefined, 0, false], [undefined, undefined, true]]);
  // [Kaori-Chani] The two held against the last frame's place draw at a rate whose frames fall at
  // several points between tics over a run's shots, 14 tics apart.
  const points = HIT_CONFIGS.filter((c) => c.body && !c.hops).map((c) => new Set(
    Array.from({ length: 11 }, (_, n) => Math.round(10 * ((n * 14 * c.clientCvars.vid_maxfps / 35)
      % 1)) % 10)).size);
  assert.deepEqual(points, [5, 5]);
  assert.ok(JITTER_MS > 2 * 1000 / 35, "a held packet waits past two of the server's tics");
  assert.ok(HIT_CONFIGS.every((c) => (!!c.jitter === !!c.secondMoves)
    && (!!c.jitter === !!c.strafes)));
});

const sector = (i, extra = {}) => ({ i, floor: 0, ceiling: 256, light: 192, color: 0xffffff, floorTex: "FLOOR4_8", ceilingTex: "CEIL3_5", ...extra });

test("netsync holds the server to the scripted changes before judging agreement", () => {
  const changed = { sectors: [sector(0), sector(1, { ceiling: 252 }), sector(2, { floor: 0 }), sector(3, { light: SYNC_AFTER.light, color: SYNC_AFTER.color, floorTex: SYNC_AFTER.floorTex })],
    sides: [{ mid: SYNC_AFTER.wallTex }], actors: [{ c: "ZombieMan", health: -5 }] };
  assert.deepEqual(serverChanged(changed), []);
  const unchanged = { sectors: [sector(0), sector(1, { ceiling: 0 }), sector(2, { floor: 64 }), sector(3, { light: 96 })], sides: [{ mid: "STARTAN2" }], actors: [{ c: "ZombieMan", health: 20 }] };
  assert.deepEqual(serverChanged(unchanged), ["no door opened", "the dim sector's light, colour or floor never changed", "the wall texture never changed", "the lift never lowered", "the zombieman lives (20 health)"]);
});

const shot = (n, target, pos, present = pos, extra = {}) => ({ n, tic: 100 + n, rewind: 98 + n, hit: target, players: [{ p: target, x: pos[0], y: pos[1], z: pos[2], px: present[0], py: present[1], pz: present[2] }], ...extra });

test("shots match by number and measure the target between the server's rewind and the shooter's client", () => {
  const server = { shots: [shot(1, 1, [100, 0, 0], [110, 0, 0]), shot(2, 1, [120, 0, 0]), shot(3, 2, [0, 0, 0])] };
  const client = { shots: [{ n: 1, players: [{ p: 1, x: 103, y: 4, z: 0 }] }, { n: 2, players: [{ p: 1, x: 120, y: 0, z: 0 }] }] };
  const o = shotOffsets(server, client, 1);
  assert.equal(o.length, 2);
  assert.equal(o[0].rewound, 5);
  assert.equal(o[0].present, Math.hypot(7, 4));
  assert.equal(o[0].back, 2);
  assert.equal(o[0].hit, true);
  assert.equal(o[1].rewound, 0);
  assert.deepEqual(shotOffsets(null, null, 1), []);
  const drawn = { shots: [shot(1, 1, [0, 0, 0], [0, 0, 0], { drawn: 98.25 })] };
  assert.equal(shotOffsets(drawn, drawn, 1)[0].back, 2.75);
  // [Kaori-Chani] The tic that player was put on, where the report says it.
  drawn.shots[0].players[0].drawn = 96.5;
  assert.equal(shotOffsets(drawn, drawn, 1)[0].back, 4.5);
});

const shotsAt = (rewound, angle = 0) => Array.from({ length: 6 }, (_, i) => ({ rewound, angle,
  present: 20, back: 2, hit: i % 2 === 0, own: 0, trace: 0, age: 0.5 }));
const aimAt = (who, extra = {}) => ({ who, yaw: who === TARGET ? 0 : 180,
  offsets: shotsAt(1.3, who === TARGET ? 0 : 180), others: shotsAt(1.9), serverShots: 6,
  clientShots: 7, observerHealth: 70, serverHealth: 70, ...extra });
const both = (target = {}, second = {}, rest = {}) =>
  judgeUnlagged("x", { aims: [aimAt(TARGET, target), aimAt(SECOND, second)], ...rest });

// [Doruk-Aksoy] The scenarios of the legacy commands' own features, which level 3 has no use for.
const LEGACY_ONLY = ["netmovebuffer.mjs", "netmoveprecision.mjs"];

test("every scenario with a netgame runs one at snapshot level 3, but for the legacy commands' own", async () => {
  const { level3Configs, scenarioOptions, templateScenarioFiles } = await import("../src/template.mjs");
  const dir = new URL("../scenarios/", import.meta.url), without = [];
  for (const f of templateScenarioFiles(fileURLToPath(dir))) {
    const url = new URL(f, dir).href;
    await import(url);
    const configs = scenarioOptions(url)?.()?.configs || [];
    if (configs.length && !level3Configs(configs).length) without.push(f);
  }
  assert.deepEqual(without.sort(), LEGACY_ONLY);
});

test("unlaggedhit holds every level that plays the others to its bars, under the gate's --matrix too", async () => {
  const { CONFIGS } = await import("../scenarios/unlaggedhit.mjs");
  const { atLevel3, playsPlayers } = await import("../src/netplay.mjs");
  const { matrixSets, withEverySideCvars } = await import("../src/template.mjs");
  const [set] = matrixSets("fua_snap_nolegacy=3");
  for (const configs of [CONFIGS, withEverySideCvars({ configs: CONFIGS }, set).configs]) {
    for (const c of configs) assert.equal(playsPlayers(c), !c.name.startsWith("legacy"), c.name);
  }
  assert.deepEqual([{ fua_snap_nolegacy: "2" }, { fua_snap_nolegacy: 1 }, { fua_snap_nolegacy: 2, fua_snap: 0 }].map((serverCvars) => playsPlayers({ serverCvars })), [true, false, false]);
  assert.equal(playsPlayers({}), true, "a config that names no level runs at the shared one");
  assert.equal(atLevel3({ serverCvars: { fua_snap_nolegacy: "2" } }), false);
  assert.equal(atLevel3({ serverCvars: { fua_snap_nolegacy: 3 } }), true, "the default is on");
  assert.equal(atLevel3({}), true, "a config that names no level runs at the shared one");
});

test("unlaggedhit passes close shots on both sides and fails each thing that breaks it", () => {
  const ok = both();
  assert.equal(ok.failed, 0);
  assert.match(ok.line, /^PASS x: at the target 6 shots, 3 hits, rewound offset p50 1\.30/);
  assert.match(ok.line, /the other's p50 1\.90 p90 1\.90 max 1\.90, the shooter's own p50 0\.00 /);
  assert.match(ok.line, /, frames 0\.50 tics before at most; at the second player 6 shots/);
  const far = shotsAt(OFFSET_BAR + 5);
  assert.match(both({ offsets: far }).line,
    /^FAIL x: the target, aimed at, sat past 2 units from where the shooter held them on 6 of 6/);
  assert.match(both({ serverShots: 12, clientShots: 6 }).line,
    /server counted 12 shots at the target and the shooter 6/);
  assert.match(both({}, { observerHealth: 100 }).line,
    /observer holds the second player at 100 health, the server at 70/);
  const two = shotsAt(1).slice(0, 2);
  assert.match(both({ offsets: two, others: two, serverShots: 2, clientShots: 2 }).line,
    /^FAIL x: only 2 shots at the target matched \(server 2, client 2\) \(/);
  assert.match(both({ others: two }).line,
    /^FAIL x: 2 of the 6 shots at the target found the second player \(/);
  assert.equal(both({}, {}, { extra: ["a fault"] }).line.startsWith("FAIL x: a fault ("), true);
});

test("unlaggedhit holds both players to the bar on every shot, whoever is aimed at", () => {
  const past = shotsAt(OFFSET_BAR + 1, 180);
  assert.match(both({}, { offsets: past }).line,
    /^FAIL x: the second player, aimed at, sat past 2 units .* on 6 of 6 shots, 3\.0 at most \(/);
  assert.match(both({}, { others: past }).line, /^FAIL x: the target, not aimed at, sat past 2/);
  assert.match(both({ others: past }).line, /^FAIL x: the second player, not aimed at, sat past 2/);
  // [Kaori-Chani] One shot of twenty fails it, where legacy is held to the target's median alone.
  const tail = Array.from({ length: 20 }, (_, i) => ({ rewound: i ? 0.3 : 9.5, present: 9,
    back: 0.5620000000000118, angle: 0, own: 0, trace: 0, age: 0.5 }));
  const one = { offsets: tail, others: tail };
  assert.match(both(one).line, /on 1 of 20 shots, 9\.5 at most; .*\(.*rewind 0\.56 tics/);
  assert.equal(both(one, {}, { level3: false }).failed, 0);
  assert.equal(both({}, { offsets: past }, { level3: false }).failed, 0, "the control's is told");
  assert.equal(both({ others: past }, {}, { level3: false }).failed, 0);
  assert.match(both({ offsets: shotsAt(3) }, {}, { level3: false }).line,
    /^FAIL x: the target, aimed at, sat 3\.0 units \(median\)/);
  const told = both({ offsets: shotsAt(3) }, {}, { level3: false, judged: false, extra: ["odd"] });
  assert.equal(told.failed, 0);
  assert.match(told.line, /^PASS x, reported only \(odd; the target, aimed at, sat 3\.0 .*: at/);
  assert.match(both({}, {}, { judged: false }).line, /^PASS x, reported only: at the target 6/);
  // [Kaori-Chani] A shooter who never turned fires at the target twice.
  assert.match(both({}, { offsets: shotsAt(1, 3) }).line,
    /^FAIL x: 6 of the shots at the second player left another way \(/);
  assert.equal(both({ offsets: shotsAt(1, 355) }, { offsets: shotsAt(1, 174.5) }).failed, 0,
    "a refire's spread");
  assert.match(both({ drawn: "drawn players: 9" }).line, / at most, drawn players: 9; at the/);
});

test("unlaggedhit reads the shooter's lines, and holds each machine to its config", () => {
  assert.equal(drawnLine("] x\ndrawn players: 9 commands | 4\r\n]"),
    "drawn players: 9 commands | 4");
  assert.match(both({ drawn: drawnLine("drawn players: 9 commands | 7 commands told it, with 0.250 "
    + "players told apart on average and 1 at most, 0 past the byte's reach, 0.41 u off at most as "
    + "told\n") }).line, /1 at most, 0 past the byte's reach, 0\.41 u off at most as told; at the/);
  assert.equal(drawnLine(null), "");
  const line = "past the byte's reach, 31 on a tic drawn ahead, 0.41 u off";
  assert.deepEqual(gapFaults({ who: TARGET, drawn: line }), []);
  for (const drawn of [line.replace("31", "0"), "drawn players: 9", undefined]) {
    assert.match(gapFaults({ who: TARGET, drawn })[0],
      /at the target was on a tic drawn ahead, so/);
  }
  const hungAt = (...zs) => [{ players: zs.map((pz, i) => ({ p: i + 1, pz })) }];
  assert.deepEqual(hungFaults(hungAt(CEILING - HEIGHT, CEILING - HEIGHT, 0), [1, 2]), []);
  assert.match(hungFaults(hungAt(CEILING - HEIGHT, 0), [1, 2])[0], /off the ceiling on 1 of 2 /);
  assert.match(hungFaults([], [1, 2])[0], /on 0 of 0 reads, so the shots tested nothing/);
  assert.equal(threadedTics("game thread: 41 tics on its own thread, 0 frames held"), 41);
  assert.equal(threadedTics("unknown command"), null);
  assert.deepEqual(machineFaults({}, 0, 0), []);
  assert.deepEqual(machineFaults({}, null, 0), [], "a public build has no such report");
  assert.deepEqual(machineFaults({ threaded: true, secondMoves: true }, 30, 4), []);
  assert.match(machineFaults({ threaded: true }, 0, 0)[0], /no tic on its game thread/);
  assert.match(machineFaults({ threaded: true }, null, 0)[0], /no tic on its game thread/);
  assert.match(machineFaults({}, 12, 0)[0], /ran 12 tics/);
  assert.match(machineFaults({ secondMoves: true }, 0, 0)[0], /no two move commands/);
});

// [Kaori-Chani] A shot as each side reports it: the server's shooter at 10 and target at 110, the
// client's last frame `lag` units behind both.
const both3 = (n, lag = 0, extra = {}) => ({
  server: { n, tic: 100, rewind: 100, hit: 1, angle: 0, ox: 0, oy: 10, oz: 0,
    players: [{ p: 1, x: 100, y: 10, z: 0, px: 100, py: 14, pz: 0 }] },
  client: { n, back: 0.5, ox: 0, oy: 10 - lag, oz: 0, tx: 0, ty: 10, tz: 0,
    players: [{ p: 1, x: 100, y: 30, z: 0, sx: 100, sy: 10 - lag, sz: 0 }], ...extra } });
const sidesOf = (shots) => [{ shots: shots.map((s) => s.server) },
  { shots: shots.map((s) => s.client) }];

test("unlaggedhit's watcher presses on to whoever isn't shot at, and is seen to watch them", () => {
  assert.equal(spyPresses(0, 2, 4), 2, "from their own eyes to the second player's");
  assert.equal(spyPresses(2, 1, 4), 3, "and on round past themselves to the target's");
  const row = (player, mirror = false) => ({ player, mirror });
  assert.deepEqual(watchFaults([row(0), row(1), row(2), row(1, true)], { player: 2 }), []);
  assert.match(watchFaults([row(2), row(2, true)], { player: 2 })[0], /wasn't watching player 2/);
  assert.match(watchFaults([row(1)], { player: 2 })[0], /holds no player 2/);
  assert.match(watchFaults(undefined, { player: 2 })[0], /holds no player 2/);
});

test("unlaggedhit measures level 3 from the last frame's shooter, and their place apart", () => {
  const [server, client] = sidesOf([both3(1), both3(2, 6), both3(3, 0, { ty: 13, back: 2.5 })]);
  const o = shotOffsets(server, client, 1, true);
  assert.deepEqual(o.map((s) => [s.rewound, s.own, s.trace, s.age]),
    [[0, 0, 0, 0.5], [0, 6, 0, 0.5], [0, 0, 3, 2.5]]);
  assert.equal(shotOffsets(server, client, 1)[0].rewound, 20, "a legacy one from the client's own");
  delete client.shots[0].ox;
  delete client.shots[1].players[0].sx;
  delete client.shots[2].tx;
  const left = shotOffsets(server, client, 1, true);
  assert.deepEqual([left.length, left[0].n, Number.isNaN(left[0].trace)], [1, 3, true]);
});

test("unlaggedhit holds a strafing shooter's shots to their last frame, on both sides", () => {
  const held = (own, trace, age = 0.5) => shotsAt(1).map((s) => ({ ...s, own, trace, age }));
  const judged = (offsets, rest = {}) => judgeUnlagged("x", { ...rest, aims: STRAFE_AIMS.map((a) =>
    ({ ...aimAt(TARGET), ...a, offsets, others: offsets })) });
  const ok = judged(held(0.4, 0));
  assert.equal(ok.failed, 0);
  assert.match(ok.line, /at the target, strafed with 6 shots, .* own p50 0\.40 .*, frames 0\.50 /);
  assert.match(ok.line, /; at the target, strafed against 6 shots/);
  assert.match(judged(held(7.5, 0)).line, /^FAIL x: 6 of 6 of the server's shots at the target, /);
  assert.match(judged(held(7.5, 0)).line, /with left past 2 units from where .* 7\.5 at most;/);
  assert.match(judged(held(0, 3)).line,
    /6 of the client's traces .* where the server's did, 3\.0 /);
  assert.match(judged(held(0, NaN)).line, /server's did, 6 from nowhere told/);
  assert.equal(judged(held(7.5, 3), { level3: false }).failed, 0);
  const old = judged([...held(0, 0), ...held(9, 9, 2.5)]);
  assert.equal(old.failed, 0, "a frame past what a command tells");
  assert.match(old.line, /, 6 older left out/);
});

test("unlaggedhit holds shots to the shooter's body with unlagged off or a jump just made", () => {
  const shots = (own, by = () => 10, rest = {}) => Array.from({ length: 5 }, (_, i) => ({ n: i,
    bx: 0, by: by(i), bz: 0, ox: 0, oy: by(i) + own, oz: 0, tx: 0, ty: by(i), tz: 0,
    players: [{ p: 1, x: 5, y: 5, z: 0, px: 5, py: 5, pz: 0, ...rest }] }));
  const judged = (server, client, rest = {}) =>
    judgeBody("x", { server: { shots: server }, client: { shots: client }, target: 1, ...rest });
  assert.match(judged(shots(0), shots(-6)).line, /^PASS x: .* 5 of 5 with the shooter shown/);
  assert.match(judged(shots(-6), shots(-6)).line,
    /^FAIL x: 5 of 5 of the server's shots left from/);
  const astray = shots(-6).map((s) => ({ ...s, ty: 4 }));
  assert.match(judged(shots(0), astray).line, /^FAIL x: 5 of 5 of the client's shots left from/);
  const untraced = shots(-6).map(({ tx, ...s }) => s);
  assert.match(judged(shots(0), untraced).line, /5 of 5 of the client's shots left/);
  assert.match(judged(shots(0, undefined, { py: 9 }), shots(-6)).line, /target was rewound on 5 /);
  assert.match(judged(shots(0), shots(0)).line, /no frame showed the shooter away .* nothing \(/);
  assert.match(judged([], []).line, /^FAIL x: only 0 shots on the server and 0 on the shooter; /);
  assert.match(judged(shots(0), shots(-6), { extra: ["odd"] }).line, /^FAIL x: odd \(/);
  const hop = (i) => LINE_Y + (i % 2) * HOP;
  assert.match(judged(shots(0, hop, { py: 9 }), shots(0, hop), { hops: true }).line,
    /^PASS x: all left from the shooter's body, 5 shots, from 2 places/);
  assert.match(judged(shots(0), shots(0), { hops: true }).line, /^FAIL x: no jump came between/);
});

test("unlaggedhit's strafing pair turn together and end where they began", () => {
  const quarters = [...Array(16).keys()];
  const [along, against] = STRAFE_AIMS.map((a) => quarters.map((q) => sidesAt(q, a.way)));
  assert.deepEqual(along.slice(0, 4).map((s) => `${s.shooter} ${s.target}`),
    ["moveleft back", "moveright forward", "moveright forward", "moveleft back"]);
  assert.deepEqual(against.slice(0, 2).map((s) => `${s.shooter} ${s.target}`),
    ["moveleft forward", "moveright back"]);
  assert.equal(along.filter((s) => s.shooter === "moveleft").length, 8);
  // [Kaori-Chani] Half a second at 16.7 units a tic, about the middle; and no refire of 14 tics.
  assert.ok((LINE_Y - 16 > 17.5 * 16.7 / 2) && (LINE_Y + HOP < ROOM[1] - 16));
  assert.ok(14 % HOP_EVERY !== 0);
  const code = scriptsFor()[2].code(10);
  assert.equal(code.filter((w) => w === HOP * 65536).length, 1);
  assert.equal(code.filter((w) => w === -HOP * 65536).length, 1);
});

test("unlaggedhit's fast target passes the old limit, between the shooter and the far wall", () => {
  const reach = FAST * LEG / 2 + FAST;
  assert.ok((TARGET_X - reach > SHOOTER_X + 32) && (TARGET_X + reach < ROOM[0] - 16));
  const code = scriptsFor()[3].code(10);
  assert.equal(code.filter((w) => w === FAST * 65536).length, LEG * 3 / 2);
  assert.equal(code.filter((w) => w === -FAST * 65536).length, LEG);
  const half = code.slice(0, (code.at(-2) - 8) / 4 - 10);
  assert.equal(half.filter((w) => w === FAST * 65536).length, LEG / 2, "loops past its first half");
  assert.equal(half.at(-1), 1, "and from the start of a tic's words");
  const shots = (speed) => [1, 1.5, 2].map((back) => ({ back, present: back * speed }));
  assert.deepEqual(fastFaults([...shots(FAST), { back: 0, present: 0 }]), []);
  assert.match(fastFaults(shots(16.7))[0], /ran at 16.7 units a tic, not past 32, so their slide/);
  assert.match(fastFaults([])[0], /ran at 0.0 units/);
  // [Doruk-Aksoy] A rewind of half a leg spans a turn as often as not, which hides how fast the target ran.
  assert.deepEqual(fastFaults([165, 88, 88, 0, 88].map((present) => ({ back: 4.13, present }))), []);
  assert.ok(HIT_CONFIGS.filter((c) => c.fast).every((c) => Number(c.lag) > 0));
});

test("unlaggedhit runs its target into the wall partway through a step, and back each time", () => {
  const [[toward, there], [away, back]] = WALL_RUNS;
  const room = WALL_FROM - 16;
  assert.ok(toward * there > -away * back, "it reaches the wall again each time");
  assert.ok((-away * back) % toward !== 0 && room % toward !== 0, "and not at a step's end");
  assert.ok(14 % (there + back) !== 0 && ROOM[0] - WALL_FROM + away * back > TARGET_X);
  const code = scriptsFor()[4].code(10);
  assert.equal(code.filter((w) => w === toward * 65536).length, there);
  assert.equal(code.filter((w) => w === away * 65536).length, back);
  assert.equal(code[(code.at(-2) - 8) / 4 - 11], PCD.DROP, "loops past the place it starts from");
  const at = (px) => [{ players: [{ p: 1, px }, { p: 2, px: 9999 }] }, {}];
  assert.deepEqual(wallFaults(at(ROOM[0] - 16.5), 1), []);
  assert.match(wallFaults(at(1540), 1)[0], /came to 1540.0 at most .* so it tested nothing/);
});

test("unlaggedhit's turning target ends each round where it began", () => {
  const sum = (k) => TURNS.reduce((n, t) => n + t[k] * t[2], 0);
  assert.deepEqual([sum(0), sum(1)], [0, 0]);
  assert.ok(14 % TURNS.reduce((n, t) => n + t[2], 0) !== 0);
  assert.equal(scriptsFor()[5].code(10).at(-2), 8 + 4 * 10);
});

test("unlaggedhit's movers stay in the room and on the line, and its steps are one series", () => {
  const quarters = [...Array(16).keys()];
  assert.deepEqual(quarters.slice(0, 8).map((q) => strafeAt(q, false)),
    [...Array(4).fill("moveleft"), ...Array(4).fill("moveright")]);
  assert.deepEqual(quarters.filter((q) => strafeAt(q, true) === null), [0, 4, 8, 12]);
  // [Kaori-Chani] A second's strafe at the fastest side speed, 13.3 a tic, is under 480 units.
  assert.ok((ROOM[0] - TARGET_X >= 480 + 16) && (SECOND_X >= 480 + 16));
  assert.ok((SHOOTER_X - SECOND_X >= 128 + STEP * STEPS) && (TARGET_X - SHOOTER_X >= 128));
  // [Kaori-Chani] Within SNAP_TELEPORT_SERIES_TICS, or each step would be drawn as a jump.
  assert.ok(EVERY <= 4);
  const code = scriptsFor(7)[1].code(10);
  assert.equal(code.filter((w) => w === STEP * 65536).length, STEPS);
  assert.equal(code.filter((w) => w === -STEP * 65536).length, STEPS);
  assert.equal(code.at(-2), 8 + 4 * 10, "back to its own first word");
});

test("netbroadcast passes when the observer saw it all and names each miss", () => {
  const seen = { itemsBefore: 2, itemsAfterServer: 0, itemsAfterObserver: 0, rocketSeen: true, serverChanged: true, diffs: [{ who: "observer", diffs: [], compared: {} }] };
  assert.equal(judgeBroadcast("x", seen).failed, 0);
  const missed = judgeBroadcast("x", { ...seen, itemsBefore: 1, itemsAfterServer: 1, itemsAfterObserver: 2, rocketSeen: false, serverChanged: false,
    diffs: [{ who: "observer player 1", diffs: [{ what: "sector 4: light 96/224 (server/client)" }], compared: {} }] });
  assert.equal(missed.failed, 1);
  for (const want of [/held 1 items before/, /picked up 1 of 2 items/, /still holds 2 item\(s\)/, /never saw the player's rocket/, /never changed the server's map/, /observer player 1: .*sector 4: light 96\/224/]) assert.match(missed.line, want);
});

test("waddownload passes clients holding the server's copy and names each that does not", () => {
  const ok = { who: "client 1", wantMd5: "aa", md5: "aa", error: null, diffs: [], compared: {} };
  assert.match(judgeDownloads("x", "m.wad", [ok, { ...ok, who: "client 2" }]).line, /^PASS x: 2 client\(s\) fetched m\.wad from the server/);
  const bad = judgeDownloads("x", "m.wad", [{ ...ok, error: "never reached GS_LEVEL" }, { ...ok, who: "client 2", md5: null },
    { ...ok, who: "client 3", md5: "bb" }, { ...ok, who: "client 4", diffs: [{ what: "sector 1: light 192/112 (server/client)" }] }]);
  assert.equal(bad.failed, 1);
  for (const want of [/client 1 never got in: never reached GS_LEVEL/, /client 2 plays without m\.wad in its download folder/,
    /client 3's m\.wad is not the server's \(md5 bb, not aa\)/, /client 4: .*sector 1: light 192\/112/]) assert.match(bad.line, want);
});

test("lanbrowse passes a LAN row under the server's name and names each miss", async () => {
  const { judgeLan, HOSTNAME, CONFIGS } = await import("../scenarios/lanbrowse.mjs");
  assert.ok(CONFIGS.every((c) => c.broadcast && c.serverCvars.sv_hostname === HOSTNAME));
  assert.equal(judgeLan("x", { row: { lan: true, name: HOSTNAME } }).failed, 0);
  assert.match(judgeLan("x", { error: "never heard it" }).line, /never got in from its LAN listing: never heard it/);
  assert.match(judgeLan("x", {}).line, /holds no row for the server/);
  const wrong = judgeLan("x", { row: { lan: false, name: "other" }, diffs: [{ what: "sector 1: light 192/112 (server/client)" }] }).line;
  for (const want of [/did not arrive by LAN broadcast/, /listed as "other"/, /client: .*sector 1/]) assert.match(wrong, want);
});

test("netmapstate holds the server to every scripted family before judging agreement", async () => {
  const { buildNetMapStateWad, serverChanged, AFTER, WALLF_NOAUTODECALS, RETARGETED } = await import("../scenarios/netmapstate.mjs");
  assert.deepEqual(lumpNames(buildNetMapStateWad()), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  const text = readWad(buildNetMapStateWad())[1].data.toString("latin1");
  for (const id of [41, 42, 43, 44]) assert.match(text, new RegExp(`id = ${id};`), `the block's walls each carry their own id, ${id} among them`);
  assert.match(text, /special = 156;[^}]*id = 45;[^}]*arg0 = 46;/, "the room's north wall is a portal onto its east wall");
  const look = { light: 160, gravity: AFTER.gravity, color: AFTER.color, fade: AFTER.fade, friction: 0.7, rotation: AFTER.rotation, scale: [2, 2, 1, 1], reflect: [0.25, 0], floorTex: AFTER.floorTex };
  const changed = { sectors: [look], sides: [{ mid: AFTER.wallTex, flags: 0 }, { mid: "STARTAN2", flags: WALLF_NOAUTODECALS }], lines: [{ flags: AFTER.lineFlags | 1, alpha: 0.5 }, { flags: 1, alpha: 1, portal: RETARGETED }] };
  assert.deepEqual(serverChanged(changed), []);
  const still = { sectors: [{ light: 160, gravity: 1, color: 0xffffff, fade: 0, friction: 0.90625, rotation: [0, 0], scale: [1, 1, 1, 1], reflect: [0, 0], floorTex: "FLOOR4_8" }],
    sides: [{ mid: "STARTAN2", flags: 0 }], lines: [{ flags: 1, alpha: 1 }] };
  assert.deepEqual(serverChanged(still), ["gravity 1", "colour 16777215", "fade 0", "friction never changed", "rotation 0,0", "floor scale never changed",
    "floor reflection never changed", "floor FLOOR4_8", "the wall texture never changed", "the wall's flags never changed", "the line's blocking or translucency never changed", `no portal leads to line ${RETARGETED}`]);
  assert.deepEqual(serverChanged({ sectors: [], sides: [], lines: [] }), ["the changed sector is not there"]);
});

test("decalnet fails a client whose fills missed a wall holding a mark, or that never reported them", async () => {
  const { judgeDecalNet } = await import("../scenarios/decalnet.mjs");
  const client = { walls: 1, flats: 1, counts: { "wall made": 1, "floor made": 1 } }, server = { walls: 0, flats: 0, counts: { "wall server": 1, "floor server": 1 } };
  assert.equal(judgeDecalNet("x", { client, server }).failed, 0);
  assert.equal(judgeDecalNet("x", { client, server, fills: { found: true, differed: 0 } }).failed, 0);
  assert.match(judgeDecalNet("x", { client, server, fills: { found: true, differed: 2, first: "sides holding decals, count 2 changed past the tic's end scan or the change logs" } }).line,
    /render copy missed 2 changes, the first sides holding decals, count 2/);
  assert.match(judgeDecalNet("x", { client, server, fills: { found: false } }).line, /gave no fua_copy_prescan_report/);
});

test("netstall passes a ping measured through the stalls and names each fault", async () => {
  const { judgeStall, CONFIGS, STALL_MS, LAG_MS, SLACK_MS } = await import("../scenarios/netstall.mjs");
  assert.equal(CONFIGS[0].serverCvars.fua_debug_server_stall_ms, STALL_MS);
  assert.equal(judgeStall("x", { pings: [LAG_MS, LAG_MS + 5, LAG_MS + SLACK_MS], playing: true }).failed, 0);
  const bad = judgeStall("x", { pings: [LAG_MS, LAG_MS + STALL_MS], playing: false }).line;
  assert.match(bad, /measured up to 400 ms for a client 100 ms away/);
  assert.match(bad, /left the game during the stalls/);
  assert.match(judgeStall("x", { pings: [], playing: true }).line, /measured no ping/);
});

test("farhitscan matches each shot's two traces and judges hits, agreement and what both clients hold", async () => {
  const { buildFarHitscanWad, matchShots, judgeFarHits, SHOTS, COLUMNS, ROWS } = await import("../scenarios/farhitscan.mjs");
  assert.deepEqual(lumpNames(buildFarHitscanWad()), ["MAP01", "TEXTMAP", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP"]);
  const text = readWad(buildFarHitscanWad())[1].data.toString("latin1");
  assert.equal((text.match(/type = 3004;/g) || []).length, COLUMNS * ROWS);
  assert.equal((text.match(/ambush = true;/g) || []).length, COLUMNS * ROWS, "MAP01's horde is deaf");
  const server = { shots: [{ n: 1, hitNetId: 40 }, { n: 2, hitNetId: 40 }, { n: 3, hitNetId: -1 }] };
  const client = { shots: [{ n: 1, traced: 1, hitNetId: 40 }, { n: 2, traced: 0, hitNetId: -1 }] };
  assert.deepEqual(matchShots(server, client), [{ n: 1, server: 40, client: 40 }, { n: 2, server: 40, client: null }, { n: 3, server: -1, client: undefined }]);
  const shots = Array.from({ length: SHOTS }, (_, i) => ({ n: i + 1, server: 40 + (i >> 1), client: 40 + (i >> 1) }));
  const health = new Map(shots.map((s) => [s.server, { server: -5, shooter: -5, observer: -5 }]));
  assert.match(judgeFarHits("x", { shots, health, bars: { hit: 0.9, agree: 0.9 } }).line, /^PASS x: 16 shots at 6,400\+ units, 16 hit, 16 traced alike on the shooter, 8 monsters hit \(8 killed\)/);
  const bad = judgeFarHits("x", { shots: shots.map((s, i) => (i < 8 ? { ...s, server: -1, client: null } : s)),
    health: new Map([[44, { server: -5, shooter: 20, observer: -5 }]]), bars: { hit: 0.9, agree: 0.9 } });
  assert.equal(bad.failed, 1);
  for (const want of [/shooter traced 8 of 16 shots/, /server hit a monster with 8 of 16 shots/, /same|hit what the server's did on 8 of 16/, /shooter holds monster 44 at 20, the server at -5/]) assert.match(bad.line, want);
});

test("netmapchange judges each change by what each client saw, its account and the zombieman", async () => {
  const { buildNetMapChangeWad, judgeChange, STEPS, aheadOf } = await import("../scenarios/netmapchange.mjs");
  const east = { x: 512, y: 512, angle: 0 }, west = { ...east, angle: 180 };
  assert.deepEqual([aheadOf(east, { x: 832, y: 512 }), aheadOf(east, { x: 96, y: 512 }), aheadOf(west, { x: 96, y: 512 }), aheadOf(east, { x: 832, y: 864 })], [true, false, true, false]);
  assert.deepEqual(lumpNames(buildNetMapChangeWad()), ["DECORATE", "MAP01", "TEXTMAP", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP", "MAP03", "TEXTMAP", "ENDMAP"]);
  assert.deepEqual(STEPS.map((s) => [s.map, s.intermission, s.by]), [["MAP02", true, "server"], ["MAP02", false, "clients"], ["MAP03", false, "server"]]);
  const good = { who: "player player 0", role: "player", sawIntermission: true, map: "MAP02", connection: "active", playing: true, account: "a1", accountBefore: "a1", serverAccount: "a1", zombieHealth: -3 };
  const agreed = { failed: 0, lines: [] };
  assert.deepEqual(judgeChange(STEPS[0], { clients: [good], zombieDied: true, agreed }), []);
  const bad = { ...good, sawIntermission: false, map: "MAP01", connection: "disconnected", playing: false, spectating: true, account: "b2", serverAccount: "c3", zombieHealth: 20 };
  const faults = judgeChange(STEPS[0], { clients: [bad], zombieDied: false, agreed: { failed: 1, lines: ["FAIL x: 1 difference(s)", "  sector 0: light"] } });
  for (const want of [/never showed the intermission/, /is on MAP01, not MAP02/, /connection is disconnected/, /came back spectating/, /plays as b2, not a1/, /holds player player 0 as c3/, /never killed/, /^FAIL x/, /^sector 0: light$/]) assert.ok(faults.some((f) => want.test(f)), String(want));
  assert.ok(!faults.some((f) => /holds the zombieman/.test(f)), "a zombieman that never died is not judged on the clients");
  assert.deepEqual(judgeChange(STEPS[1], { clients: [{ ...good, sawIntermission: false, zombieHealth: 20 }], zombieDied: true, agreed }), ["player player 0 holds the zombieman at 20"]);
  assert.deepEqual(judgeChange(STEPS[1], { clients: [{ ...good, account: "", playing: false }], zombieDied: true, agreed }), ["player player 0 came back not in the game", "player player 0 has no account"]);
  assert.deepEqual(judgeChange(STEPS[2], { clients: [{ ...good, sawIntermission: false, map: "MAP03" }], zombieDied: true, agreed }), []);
});

// [Doruk-Aksoy] A woken zombieman's strays woke the pair behind the player, which then stood off the line of fire past the shooter's 8 s.
test("netmapchange's zombiemen stand where they wake and never fire, and still read as zombiemen", async () => {
  const { DECORATE, STANDING_ZOMBIE, buildNetMapChangeWad } = await import("../scenarios/netmapchange.mjs");
  assert.match(DECORATE, new RegExp(`^actor ZXStandingZombie ${STANDING_ZOMBIE}\\n\\{`), "a zombieman of its own, inheriting nothing");
  assert.match(DECORATE, /See:\s+POSS A -1\s+Stop/);
  assert.doesNotMatch(DECORATE, /A_Chase|Melee|Missile|A_PosAttack|replaces|: ZombieMan/);
  assert.match(DECORATE, /Health 20/);
  assert.match("ZXStandingZombie", /zombie/i);
  const things = buildNetMapChangeWad().toString("latin1").match(/type = (\d+);/g).map((t) => Number(t.match(/\d+/)[0]));
  assert.equal(things.filter((t) => t === STANDING_ZOMBIE).length, 36, "four in each of three rooms on three maps");
});

// [Doruk-Aksoy] A loopback reconnect once killed nothing with no word of why, so a step with no kill says where the pawn and each zombieman stood.
test("netmapchange's no-kill failure says where the pawn faced and which zombiemen were ahead", async () => {
  const { noKillScene, judgeChange, STEPS } = await import("../scenarios/netmapchange.mjs");
  const pawn = { x: 512.4, y: 512, angle: 0 };
  const actors = [{ c: "ZombieMan", x: 832, y: 512, health: -5 }, { c: "ZombieMan", x: 96, y: 512, health: 20 }, { c: "DoomPlayer", x: 512, y: 512, health: 100 }];
  assert.equal(noKillScene(pawn, actors), "the pawn at (512, 512) facing 0; zombiemen (832, 512) health -5 ahead, (96, 512) health 20");
  assert.equal(noKillScene(null, []), "no pawn for the player; zombiemen none");
  assert.equal(noKillScene(pawn, undefined), "the pawn at (512, 512) facing 0; zombiemen none");
  const faults = judgeChange(STEPS[1], { clients: [], zombieDied: false, agreed: { failed: 0, lines: [] }, missed: "the pawn at (1, 2) facing 0; zombiemen none" });
  assert.deepEqual(faults, ["the player's shots never killed a zombieman on the server (the pawn at (1, 2) facing 0; zombiemen none)"]);
});

test("netmusic builds its wad and deflated pk3, reads what a client hears and holds, and names each client that hears or holds otherwise", async () => {
  const { buildNetMusicWad, buildNetMusicPk3, silentWav, parseHeard, parseMusicCache, cacheFaults, judgeNetMusic, STEPS, SONGS, CONFIGS, QUIET } = await import("../scenarios/netmusic.mjs");
  assert.deepEqual(lumpNames(buildNetMusicWad()), ["MAPINFO", ...SONGS, "MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.match(readWad(buildNetMusicWad())[0].data.toString("latin1"), /music = "FUASONG1"/);
  const files = readPk3(buildNetMusicPk3());
  assert.deepEqual(files.map((f) => f.name), ["mapinfo.txt", "music/fuasong1.wav", "music/fuasong2.wav", "music/fuasong3.wav", "maps/map01.wad"]);
  assert.ok(files.every((f) => f.deflated), "every file deflated, as a mod ships them");
  assert.deepEqual(lumpNames(files[4].data), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.songsKept, !!c.wad, c.clientCvars]), [["wad", 0, false, QUIET], ["pk3", 3, true, QUIET]]);
  const song = silentWav(0.5, 8000);
  assert.equal(song.length, 44 + 4000);
  assert.equal(song.toString("latin1", 0, 4) + song.toString("latin1", 8, 16) + song.toString("latin1", 36, 40), "RIFFWAVEfmt data");
  assert.deepEqual([song.readUInt32LE(4), song.readUInt32LE(24), song.readUInt16LE(34), song.readUInt32LE(40), song[44]], [36 + 4000, 8000, 8, 4000, 0x80]);
  assert.equal(parseHeard("currently playing fuasong2\n", "Current relative volume is 0.50\n"), "FUASONG2 @ 0.50");
  assert.equal(parseHeard("no music playing\n", ""), "nothing @ ?");
  const kept = parseMusicCache("music/fuasong1.wav: 10 KB\n3 songs kept, 32 KB of 131072 KB\nmusic changes since the level's precache: 2 from memory, 0 inflated\n");
  assert.deepEqual(kept, { kept: 3, fromMemory: 2, inflated: 0 });
  assert.deepEqual(parseMusicCache('Unknown command "fua_musiccache"'), { kept: null, fromMemory: null, inflated: null });
  const none = { kept: 0, fromMemory: 0, inflated: 0 };
  assert.deepEqual(cacheFaults({ server: none, player: kept, joiners: [{ ...kept, fromMemory: 0 }] }, 3), []);
  assert.deepEqual(cacheFaults({ server: none, player: none, joiners: [none] }, 0), []);
  assert.deepEqual(cacheFaults({ server: { kept: 3 }, player: { kept: 0, fromMemory: 0, inflated: 2 }, joiners: [{ kept: null, inflated: null }] }, 3),
    ["the server keeps 3 songs, not 0", "the player keeps 0 songs, not 3", "the player inflated a song at 2 music changes", "late joiner 1 keeps ? songs, not 3",
      "late joiner 1 inflated a song at ? music changes", "the player played 0 music changes from memory, not at least 2"]);
  assert.deepEqual(cacheFaults({ server: {}, player: kept, joiners: [] }, 0), ["the server keeps ? songs, not 0", "the player keeps 3 songs, not 0", "the player played 2 music changes from memory, not 0"]);
  const rows = STEPS.map((s) => ({ step: s.name, want: s.want, player: s.want, joiner: s.want }));
  const caches = { server: none, player: kept, joiners: [kept, kept, kept] };
  assert.match(judgeNetMusic("x", { rows, caches, songsKept: 3 }).line, /^PASS x: .* 3 steps hear FUASONG2 @ 1\.00, then FUASONG2 @ 0\.50, then FUASONG3 @ 1\.00; each keeps 3 songs and inflated none at a change$/);
  const bad = judgeNetMusic("x", { rows: rows.map((r, i) => (i === 2 ? { ...r, joiner: "FUASONG3 @ 0.50" } : i === 1 ? { ...r, player: "FUASONG2 @ 1.00" } : r)), caches, songsKept: 3 });
  assert.equal(bad.failed, 1);
  assert.equal(bad.line, "FAIL x: after SetMusicVolume(0.5), the player hears FUASONG2 @ 1.00, not FUASONG2 @ 0.50; after SetMusic(FUASONG3), the client joining then hears FUASONG3 @ 0.50, not FUASONG3 @ 1.00");
  assert.match(judgeNetMusic("x", { rows, caches, songsKept: 0 }).line, /^FAIL x: the player keeps 3 songs, not 0; late joiner 1/);
});

test("netjoinmapchange puts the change in MAP01's closed script and fails a joiner refused, left behind or never playing", async () => {
  const { buildNetJoinMapChangeWad, judgeJoin, SCRIPT, CONFIGS } = await import("../scenarios/netjoinmapchange.mjs");
  const lumps = readWad(buildNetJoinMapChangeWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP"]);
  const behavior = lumps[2].data;
  assert.equal(behavior.readInt32LE(behavior.readInt32LE(4) + 4), SCRIPT, "a closed script only puke runs");
  assert.ok(behavior.toString("latin1").includes("map MAP02"));
  assert.ok(CONFIGS.every((c) => c.players === 0 && c.observers === 0) && CONFIGS.some((c) => c.lag));
  assert.deepEqual(CONFIGS.filter((c) => c.gap).map((c) => c.serverCvars), [{ fua_debug_map_on_join: "MAP02" }]);
  const good = { heldMap: "MAP01", serverMap: "MAP02", clientMap: "MAP02", playing: true, trouble: null };
  assert.deepEqual(judgeJoin(good), []);
  assert.deepEqual(judgeJoin({ ...good, trouble: "Level authentication failed.", clientMap: "MAP01", playing: false }),
    ["the joiner was refused: \"Level authentication failed.\"", "the joiner is on MAP01, not MAP02", "the server does not hold the joiner playing"]);
  assert.deepEqual(judgeJoin({ ...good, heldMap: "MAP02", serverMap: undefined, clientMap: undefined }),
    ["the empty server ran the change before anybody joined (on MAP02), so the race was never set up", "the server is on no map, not MAP02", "the joiner is on no map, not MAP02"]);
});

test("devmode fails a client of a server without cheats that kept or ran a dev-mode tool, and one with cheats that was refused", async () => {
  const { judgeDevMode, toolFaults, CONFIGS, TOOLS } = await import("../scenarios/devmode.mjs");
  assert.deepEqual(CONFIGS.map((c) => [c.cheats !== false, c.clientCvars.fua_mesh_sky, c.clientCvars.cl_fua_hitbox]), [[false, 0, 1], [true, 0, 1]]);
  const [sky, hitbox] = TOOLS;
  const refused = (name) => `${name} is a dev-mode tool: sv_cheats must be true on this server.\n`;
  const closed = { joined: "true", set: { text: refused("fua_mesh_sky"), value: "true" }, run: refused("fua_mesh_blank"), server: "false", flipped: "false" };
  const closedHitbox = { joined: "false", set: { text: refused("cl_fua_hitbox"), value: "false" }, run: refused("fua_hitbox"), server: "true", flipped: "true" };
  const closedLinks = { joined: "true", set: { text: refused("fua_dg_lightlinks"), value: "true" }, run: refused("fua_light"), server: "false", flipped: "false" };
  const closedAtlas = { joined: "true", set: { text: refused("fua_dg_spriteatlas"), value: "true" }, run: "", server: "false", flipped: "false" };
  // [Kaori-Chani] features/net-snapshot: the module's two, each a client's own 1 over a default of 0.
  const closedCensus = { joined: "false", set: { text: refused("fua_csnap_loopcensus"), value: "false" }, run: refused("fua_snap_verify"), server: "true", flipped: "true" };
  const closedLate = { joined: "false", set: { text: refused("fua_csnap_debug_applylate"), value: "false" }, run: refused("fua_snap_sectorcheck"), server: "true", flipped: "true" };
  assert.equal(judgeDevMode("MAP01 nocheats", false, [closed, closedHitbox, closedLinks, closedAtlas, closedCensus, closedLate]).failed, 0);
  // [rc4l] What a build without the gate reads: the client keeps and uses every tool.
  const before = judgeDevMode("MAP01 nocheats", false, [
    { ...closed, joined: "false", set: { text: "", value: "false" }, run: "12 mesh pieces blanked\n" },
    { ...closedHitbox, joined: "true", set: { text: "", value: "true" }, run: "Hitbox overlay off.\n" },
    { ...closedLinks, joined: "false", set: { text: "", value: "false" }, run: "usage: fua_light <radius> [r g b] [dz]\n" },
    { ...closedAtlas, joined: "false", set: { text: "", value: "false" } },
    { ...closedCensus, joined: "true", set: { text: "", value: "true" }, run: "Usage: fua_snap_verify <file.zsnap> [skew]\n" },
    { ...closedLate, joined: "true", set: { text: "", value: "true" }, run: "usage: fua_snap_sectorcheck <tag>\n" }]);
  assert.equal(before.failed, 1);
  for (const want of [/own fua_mesh_sky 0 read false, not true/, /was not told fua_mesh_sky/, /fua_mesh_sky 0, fua_mesh_sky read false/, /fua_mesh_blank ran on a client/,
    /own cl_fua_hitbox 1 read true, not false/, /fua_hitbox ran on a client/, /own fua_dg_lightlinks 0 read false, not true/, /fua_light ran on a client/,
    /own fua_dg_spriteatlas 0 read false, not true/, /was not told fua_dg_spriteatlas/,
    /own fua_csnap_loopcensus 1 read true, not false/, /fua_snap_verify ran on a client/,
    /own fua_csnap_debug_applylate 1 read true, not false/, /fua_snap_sectorcheck ran on a client/]) assert.match(before.line, want);
  // [rc4l] A tool without a command is never judged on one.
  assert.doesNotMatch(before.line, /undefined/);
  assert.match(toolFaults(sky, false, { ...closed, server: "true", flipped: null }).join("; "), /server.s own console, fua_mesh_sky 0 read true.*cheats on, the client.s own fua_mesh_sky 0 read nothing, not false/);
  const open = { joined: "false", set: { text: "", value: "true" }, run: "12 mesh pieces blanked\n", server: "false", flipped: "true" };
  const openHitbox = { joined: "true", set: { text: "", value: "false" }, run: "Hitbox overlay on.\n", server: "true", flipped: "false" };
  const openLinks = { joined: "false", set: { text: "", value: "true" }, run: "usage: fua_light <radius> [r g b] [dz]\n", server: "false", flipped: "true" };
  const openAtlas = { joined: "false", set: { text: "", value: "true" }, run: "", server: "false", flipped: "true" };
  const openCensus = { joined: "true", set: { text: "", value: "false" }, run: "Usage: fua_snap_verify <file.zsnap> [skew]\n", server: "true", flipped: "false" };
  const openLate = { joined: "true", set: { text: "", value: "false" }, run: "usage: fua_snap_sectorcheck <tag>\n", server: "true", flipped: "false" };
  assert.equal(judgeDevMode("MAP01 cheats", true, [open, openHitbox, openLinks, openAtlas, openCensus, openLate]).failed, 0);
  assert.match(toolFaults(sky, true, { ...open, set: { text: refused("fua_mesh_sky"), value: "false" }, run: refused("fua_mesh_blank") }).join("; "), /refused fua_mesh_sky with cheats on.*fua_mesh_blank did not run/);
  assert.match(toolFaults(hitbox, true, { ...openHitbox, flipped: "true" }).join("; "), /cheats off, the client.s own cl_fua_hitbox 1 read true, not false/);
});

test("netonetime's map has the one-time switch and lines, and its judges name each action a world lacks", async () => {
  const { buildNetOneTimeWad, oneTimeFaults, worstBlock, SECTOR, AFTER, CONFIGS, PICTURE_FROM_Y } = await import("../scenarios/netonetime.mjs");
  const lumps = readWad(buildNetOneTimeWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "ENDMAP"]);
  const text = lumps[1].data.toString("latin1");
  assert.equal((text.match(/playeruse = true;/g) || []).length, 1, "the switch");
  assert.equal((text.match(/playercross = true;/g) || []).length, 2, "the door and platform lines");
  assert.ok(!/repeatspecial/.test(text), "every action one-time");
  assert.ok(CONFIGS.some((c) => c.observers) && CONFIGS.some((c) => c.gapMs) && CONFIGS.some((c) => c.survival) && CONFIGS.some((c) => c.players === 1 && !c.observers && !c.survival));
  const at = (i, floor, ceiling) => ({ i, floor, ceiling });
  const done = { sectors: [at(0, 0, 256), at(SECTOR.lower, AFTER.lowerFloor, 256), at(SECTOR.door, 0, 252), at(SECTOR.plat, AFTER.platFloor, 256)], sides: [{ mid: AFTER.switchTex }] };
  assert.deepEqual(oneTimeFaults(done), []);
  const start = { sectors: [at(0, 0, 256), at(SECTOR.lower, 64, 256), at(SECTOR.door, 0, 0), at(SECTOR.plat, 0, 256)], sides: [{ mid: "SW1STRTN" }] };
  assert.equal(oneTimeFaults(start).length, 4);
  // [Doruk-Aksoy] A block's worth of difference counts below the teammate panel's rows and not inside them.
  const frame = (w, h, fill) => ({ w, h, channels: 3, data: Buffer.alloc(w * h * 3, fill) });
  const a = frame(32, PICTURE_FROM_Y + 32, 0), b = frame(32, PICTURE_FROM_Y + 32, 0);
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) b.data.fill(90, (y * 32 + x) * 3, (y * 32 + x) * 3 + 3);
  assert.equal(worstBlock(a, b).d, 0, "the panel's rows are left out");
  for (let y = PICTURE_FROM_Y; y < PICTURE_FROM_Y + 16; y++) for (let x = 16; x < 32; x++) b.data.fill(90, (y * 32 + x) * 3, (y * 32 + x) * 3 + 3);
  assert.deepEqual(worstBlock(a, b), { d: 90, x: 16, y: PICTURE_FROM_Y });
});

test("singlereload judges each stage's pictures against the first and names a missing capture", async () => {
  const { judgeStage } = await import("../scenarios/singlereload.mjs");
  const { LOOK_ANGLES, PICTURE_FROM_Y } = await import("../scenarios/netonetime.mjs");
  const frames = { same: { w: 16, h: PICTURE_FROM_Y + 16, channels: 3, data: Buffer.alloc(16 * (PICTURE_FROM_Y + 16) * 3, 10) } };
  frames.moved = { ...frames.same, data: Buffer.alloc(frames.same.data.length, 200) };
  const decode = (name) => frames[name];
  const pass = judgeStage("stage", LOOK_ANGLES.map(() => "same"), LOOK_ANGLES.map(() => "same"), decode);
  assert.equal(pass.failed, 0);
  assert.ok(pass.lines.every((l) => l.startsWith("PASS stage")));
  const fail = judgeStage("stage", LOOK_ANGLES.map(() => "same"), [null, "moved", "same"], decode);
  assert.equal(fail.failed, 2);
  assert.match(fail.lines[0], /^FAIL stage \d+: no capture$/);
  assert.match(fail.lines[1], /drawn otherwise than the first time \(worst block 190\.0/);
});
