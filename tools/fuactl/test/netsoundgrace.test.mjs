// [Kaori-Chani] The entergrace A/B scenario: its gunner and four missiles, the configs it compares,
// and the parsers and judge of each machine's sound lines over the window.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, GUNNER_SPOT, WALL_X, SHOTS, VOLLEY_TICS, GRACES, DECORATE,
  SCRIPTS, CONFIGS, buildGraceMap, buildGracePk3, serverSounds, clientSounds, graceFaults,
  graceText } from "../scenarios/netsoundgrace.mjs";

test("the gunner stands dormant at the west end facing the wall, the starts off its line", () => {
  const things = buildGraceMap().things;
  const [gunner] = things.filter((t) => t.type === GUNNER_ED);
  assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
    [...GUNNER_SPOT, 0, GUNNER_TID, true]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(Math.abs(s.y - GUNNER_SPOT[1]) > 128, "a start off the line");
  assert.ok(buildGracePk3().toString("latin1").includes("decorate.txt"));
});

test("each missile reaches the wall about its age, either side of 2 and 18 frames", () => {
  const flight = WALL_X - GUNNER_SPOT[0];
  for (const s of SHOTS) assert.ok(Math.abs(flight / s.speed - s.age) < 1, s.cls);
  assert.ok(SHOTS.some((s) => s.age > 2 && s.age < 18) && SHOTS.some((s) => s.age > 18));
});

test("a volley fires each missile once, then waits, each with a launch and a death sound", () => {
  assert.ok(DECORATE.includes(`Actor ${GUNNER} ${GUNNER_ED}`));
  for (const s of SHOTS) {
    assert.ok(DECORATE.includes(`A_SpawnProjectile("${s.cls}", 32, 0, 0, CMF_AIMDIRECTION)`));
    assert.ok(DECORATE.includes(`Actor ${s.cls} : ZxGraceShot`));
    assert.ok(DECORATE.includes(`Speed ${s.speed}`));
  }
  assert.equal((DECORATE.match(/TROO F 0 A_SpawnProjectile/g) || []).length, SHOTS.length - 1);
  assert.ok(DECORATE.includes(`TROO F ${VOLLEY_TICS} A_SpawnProjectile("${SHOTS.at(-1).cls}"`));
  assert.ok(DECORATE.includes('SeeSound "imp/attack"'));
  assert.ok(DECORATE.includes('DeathSound "imp/shotx"'));
});

test("a puked script wakes the gunner", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
});

test("each grace runs at level 3 on the server, on the LAN and at 100 ms", () => {
  assert.deepEqual(GRACES, [18, 2, 0]);
  assert.equal(CONFIGS.length, 6);
  for (const c of CONFIGS) {
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
    assert.equal(c.serverCvars.fua_snap, 1);
    assert.ok(GRACES.includes(c.serverCvars.fua_snap_sound_entergrace));
    assert.equal(c.clientCvars, undefined, "the clients never read the grace");
    assert.equal(c.lag, c.name.endsWith("ping100") ? "100,100" : undefined);
  }
});

const SERVER_LINES = [
  "[snap] sound events: 40 sent (30 positional, 0 from routed cosmetics), 2 culled (5% inaudible)",
  "[snap] sound ids: 38 by id, 2 by name (0 id range, 2 channel, 0 switch off, 0 client not"
    + " matched) | clients 2 matched, 0 DIFFER (names), 0 unanswered | fua_snap_soundids 1",
  "[snap] sound events: 10 sent (4 positional, 0 from routed cosmetics), 0 culled (0% inaudible)",
  "[snap] sound ids: 10 by id, 0 by name (0 id range, 0 channel, 0 switch off, 0 client not"
    + " matched) | clients 2 matched, 0 DIFFER (names), 0 unanswered | fua_snap_soundids 1",
].join("\n");

const CLIENT_LINES = [
  "[snap] point sounds: 3 on the mirror at once, 5 re-attached (+1 late), 0 refused at the start,"
    + " 9 ended at the point, 0 not tracked (list full), 1 mirror channel busy | 2 pending",
  "[snap] sound ids: table matched (server 900 names, here 900) | 20 played by id, 0 DROPPED,"
    + " 0 for another map",
  "[snap] point sounds: 1 on the mirror at once, 0 re-attached (+0 late), 2 refused at the start,"
    + " 1 ended at the point, 0 not tracked (list full), 0 mirror channel busy | 0 pending",
].join("\n");

test("a server's sound lines over the window are summed, none read as null", () => {
  assert.deepEqual(serverSounds(SERVER_LINES),
    { sent: 50, positional: 34, culled: 2, byId: 48, byName: 2 });
  assert.equal(serverSounds("[snap] frames: 1"), null);
});

test("a client's point sounds and sounds by id are summed, none read as null", () => {
  assert.deepEqual(clientSounds(CLIENT_LINES), { onMirror: 4, attached: 5, late: 1, refused: 2,
    ended: 10, untracked: 0, busy: 1, byId: 20, dropped: 0 });
  assert.equal(clientSounds("[snap] frames: 1"), null);
  assert.equal(clientSounds(CLIENT_LINES.split("\n")[1]).onMirror, 0, "a line alone is enough");
});

test("a window fails on a missing line, nothing sent or a drop, and else gives figures", () => {
  const server = serverSounds(SERVER_LINES), client = clientSounds(CLIENT_LINES);
  assert.deepEqual(graceFaults(server, [["the player's client", client]]), []);
  assert.deepEqual(graceFaults(null, [["c", null]]), ["the server printed no sound events line",
    "c printed no point sounds or sound ids line"]);
  assert.deepEqual(graceFaults({ ...server, sent: 0 }, []),
    ["the server sent no sounds in the window"]);
  assert.deepEqual(graceFaults(server, [["c", { ...client, dropped: 3 }]]),
    ["c DROPPED 3 sound(s) sent by id"]);
  const text = graceText(server, [["the player's client", client]]);
  assert.match(text, /^server sent 50 \(34 positional, 48 by id, 2 by name\), 2 culled \| /);
  assert.match(text, /the player's client: points 4 on the mirror, 5 re-attached \(\+1 late\), /);
  assert.match(text, /10 ended at the point, 2 refused, 0 untracked, 1 busy; 20 played by id$/);
});
