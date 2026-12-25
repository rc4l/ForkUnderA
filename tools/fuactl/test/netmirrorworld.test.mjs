import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { withEverySideCvars } from "../src/template.mjs";
import { refOf } from "../scenarios/acshandles.mjs";
import { buildNetMirrorWorldPk3, rowsOf, judgeA, judgeB, judgeC, judgeD, judgeE, judgeF, judgeG,
  judgeH, judgeI, judgeIServer, judgeJ, judgeShots, shotTotals, judgePuffs, judgeRouted,
  judgeFServer, judgeEServer, B_OFF, BLAST_REACH, LANE, J_SPOT, J_SPEED, J_LEAD, J_TICS,
  CONFIGS, BARRELS, SHOTS, VICTIM_HEALTH, OVERKILL, A_HEALTH, BARREL_HEALTH, B_SPOT, TRACER_SPOT,
  LANE_BARREL, VICTIM, SPARKER, ZOMBIES, SHOOTER_X, SHOOTER_Y, TID, AREA, serverLevel,
  serverEvents, clientStats, eventsReceived, judgeIEvents, SMOKE_LIFE, judgeK, castersOf,
  gameThreadOn, K_A, K_B, K_C, K_D, kBallIds,
  K_BLOCK_X, K_STACK, K_STACK_MAX, K_SPEED, judgeL, L_SPOT, judgeM, M_SPOT, judgeN, judgeNRemove,
  judgeNServer, N_SPOT, N_TRACE, N_SHIFT }
  from "../scenarios/netmirrorworld.mjs";

test("netmirrorworld's map carries its scripts, and it runs level 3 against level 2", () => {
  const files = readPk3(buildNetMirrorWorldPk3());
  assert.deepEqual(files.map((f) => f.name), ["maps/MAP01.wad", "decorate.txt"]);
  assert.match(String(files[1].data), /SeeSound "weapons\/pistol"/);
  assert.match(String(files[1].data),
    /actor MwSoundPistol : Pistol\n\{\n  \+WEAPON\.NOAUTOFIRE\n  \+WEAPON\.NOALERT/);
  assert.match(String(files[1].data), /A_FireBullets\(0, 0, 1, 5, "MwSoundPuff"\)/);
  assert.match(String(files[1].data), /actor MwLanePost : ExplosiveBarrel\n\{\n  Health 1000000/);
  assert.match(String(files[1].data), /actor MwVictim : Zombieman\n/);
  const stander = /actor MwStander 20690\n\{[^]*?\n\}\n/.exec(String(files[1].data))[0];
  assert.match(stander, /\n {2}Monster\n {2}\+DONTTHRUST\n {2}States\n/);
  assert.match(stander, /Spawn:\n {4}POSS A -1\n {4}Stop\n/);
  assert.doesNotMatch(stander, /See:|Pain:|A_Look|NOBLOOD|-SHOOTABLE/, "it stands, and bleeds");
  const udmf = String(readWad(files[0].data).find((l) => l.name === "TEXTMAP").data);
  assert.equal(udmf.match(/type\s*=\s*20690;/g)?.length, ZOMBIES.length);
  assert.match(String(files[1].data),
    /actor MwShot\n\{\n  \+CLIENTSIDEONLY\n  \+NOINTERACTION\n  \+MISSILE/);
  assert.match(String(files[1].data),
    /actor MwSparker : Zombieman\n\{\n  -SHOOTABLE\n  \+NEVERTARGET\n  States/);
  assert.match(String(files[1].data), /A_SpawnObject\("MwSpark"\)/);
  assert.match(String(files[1].data), /A_SpawnProjectile\("MwShot", 32, 0, 0, 0, 0, 8\)/);
  assert.match(String(files[1].data), /A_SpawnItemEx\("MwExSpark", 0, 0, 0, 0, 0, 0, 0, 128\)/);
  assert.match(String(files[1].data), /actor MwSeeker\n\{[^}]*\+MISSILE[^}]*\+SEEKERMISSILE/);
  assert.match(String(files[1].data),
    /BAL1 A 1 A_CustomMissile\("MwBallTrail", 0, 0, 0, 0\)\n {4}BAL1 B 1/,
    "two flight frames, so a ball's records change state in flight");
  assert.match(String(files[1].data),
    /actor MwBallLoop : MwBall\n\{\n {2}States\n {2}\{\n {2}Spawn:\n {4}BAL1 A 1 [^\n]*\n {4}Loop\n/,
    "ball C flies one looping state, so no record takes its ring out of its first seed");
  assert.match(String(files[1].data), /actor MwBallTrail\n\{[^}]*\+MISSILE\n {2}\+NOCLIP\n/,
    "a trail at the stop survives its spawn move against the block");
  assert.match(String(files[1].data), /A_CustomMissile\("MwTrail", 0, 0, 0, 0\)/);
  assert.match(String(files[1].data),
    /actor MwTrail\n\{\n  \+CLIENTSIDEONLY\n  \+NOINTERACTION\n  \+MISSILE/);
  const lumps = readWad(files[0].data).map((l) => l.name);
  assert.deepEqual(lumps, ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(CONFIGS.map(serverLevel), [3, 3, 2, 3]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_cosmetic_events),
    [undefined, undefined, undefined, 0]);
  assert.deepEqual(CONFIGS.map(serverEvents), [2, 2, 2, 0]);
  assert.deepEqual(CONFIGS.map((c) => c.name),
    ["level3-lan", "level3-ping100", "level2-lan", "level3-events0"]);
  assert.ok(CONFIGS.every((c) => !("level" in c) && !("events" in c)));
  assert.ok(CONFIGS.every((c) => c.clientCvars.cl_clientsidepuffs === 1));
});

test("netmirrorworld reads each tag's rows of numbers", () => {
  const text = "x\nmwa 0 65 1 65 1 1 1\nmwa 1 -2\nmwab 3\n";
  assert.deepEqual(rowsOf(text, "mwa"), [[0, 65, 1, 65, 1, 1, 1], [1, -2]]);
  assert.deepEqual(rowsOf(undefined, "mwc"), []);
});

test("netmirrorworld's part A wants each barrel the activator, then found by its net id", () => {
  const ok = [0, 1, 2].map((i) => [i, 65 + i, 1, 65 + i, 1, 1, 1]);
  assert.deepEqual(judgeA(ok), []);
  assert.deepEqual(judgeA(ok.slice(1)), ["A: barrel 0 logged nothing"]);
  const level3 = [0, 1, 2].map((i) => [i, 65 + i, 0, 0, 0, 0, 0]);
  assert.equal(judgeA(level3).length, 6);
  assert.match(judgeA(level3)[0], /activator read class 0, net id 0/);
});

test("netmirrorworld judges counts, a trace, a stale handle and a fresh barrel", () => {
  const n = BARRELS.length;
  assert.deepEqual(judgeC([[n, 1, n, n]], n), []);
  assert.match(judgeC([[0, 0, 0, 0]], n)[0], /ThingCountName 0/);
  assert.deepEqual(judgeC([], n), ["C: logged nothing"]);
  assert.deepEqual(judgeD([[4]]), []);
  assert.match(judgeD([[3]])[0], /hit type 3/);
  assert.deepEqual(judgeE([[refOf(1, 1), 1]], [[0]]), []);
  assert.match(judgeE([[refOf(1, 1), 1]], [[1]])[0], /handle read 1/);
  assert.deepEqual(judgeE([[0, 0]], [[0]]), ["E: the handle by net id was 0, valid 0"]);
  assert.deepEqual(judgeE([], [[0]]), ["E: logged no handle"]);
  assert.deepEqual(judgeB([[70, 1, 70]]), []);
  assert.match(judgeB([[70, 0, 0]])[0], /class 0, net id 0/);
});

test("netmirrorworld's part E fails by name when its barrel was hurt or gone on the server", () => {
  assert.deepEqual(judgeEServer([[1, BARREL_HEALTH]]), []);
  assert.deepEqual(judgeEServer([]), ["E: the server logged nothing as the clients looked"]);
  assert.deepEqual(judgeEServer([[0, 0]]),
    ["E: the barrel was gone on the server as the clients looked"]);
  assert.deepEqual(judgeEServer([[1, 4]]),
    ["E: the barrel's health was 4 on the server as the clients looked, not 20"]);
});

test("netmirrorworld's part F wants the server's health by net id, a dead monster dead", () => {
  const dead = VICTIM_HEALTH - OVERKILL;
  assert.deepEqual(judgeF([[1, A_HEALTH, 1, dead, 0x50, 1]]), []);
  assert.deepEqual(judgeF([]), ["F: logged nothing"]);
  const level3Today = judgeF([[1, 20, 1, 20, 0x30, 0]]);
  assert.equal(level3Today.length, 4);
  assert.match(level3Today[0], /barrel a's health read 20, not 10/);
  assert.match(level3Today[1], /victim's health read 20, not -99980/);
  assert.match(level3Today[2], /read the victim as 48, not a dead monster/);
  assert.match(level3Today[3], /found 0, not 1/);
  assert.match(judgeF([[0, A_HEALTH, 1, dead, 0x50, 1]])[0], /gave 0 and 1/);
});

test("netmirrorworld's part F fails by name when barrel a was hurt before its wound", () => {
  assert.deepEqual(judgeFServer([[1, BARREL_HEALTH]]), []);
  assert.deepEqual(judgeFServer([]), ["F: logged nothing before barrel a's wound"]);
  assert.deepEqual(judgeFServer([[0, 0]]), ["F: barrel a was gone before the server wounded it"]);
  assert.deepEqual(judgeFServer([[1, 17]]),
    ["F: barrel a's health was 17 before the server wounded it, not 20"]);
});

test("netmirrorworld's part G wants all three spawns, the A_SpawnItemEx one the control", () => {
  assert.deepEqual(judgeG([[3, 2, 4]]), []);
  assert.deepEqual(judgeG([]), ["G: logged nothing"]);
  assert.deepEqual(judgeG([[0, 0, 4]]), ["G: A_SpawnObject spawned no MwSpark",
    "G: A_SpawnProjectile spawned no MwShot"]);
  assert.match(judgeG([[0, 0, 0]])[0], /control spawned no MwExSpark/);
});

test("netmirrorworld's part H wants a wound out of view read within its tics", () => {
  assert.deepEqual(judgeH([[1, 15]]), []);
  assert.deepEqual(judgeH([]), ["H: logged nothing"]);
  assert.deepEqual(judgeH([[0, 20]]), ["H: SetActivatorByNetID gave 0"]);
  assert.match(judgeH([[1, 20]])[0], /read 20 after 15 tics, not 15/);
});

test("netmirrorworld's part I wants tracer smoke on a client once tracers flew", () => {
  assert.deepEqual(judgeI([[30]], [[30, 2]]), []);
  assert.deepEqual(judgeI([[1]], [[30, 2]]), [], "any smoke, however little");
  assert.deepEqual(judgeI([[12]], [[30, 2]]), [], "0.41 times, a ring seeded a tic off");
  assert.deepEqual(judgeI([[45]], [[30, 2]]), [], "1.50 times, the same the other way");
  assert.deepEqual(judgeI([[74]], [[30, 2]]), [], "just under 2.5 times");
  assert.match(judgeI([[0]], [[30, 2]])[0],
    /0 RevenantTracerSmoke on this client against 30 on the server, not more than 0 and under/);
  assert.match(judgeI([[75]], [[30, 2]])[0], /75 RevenantTracerSmoke .* under 2.5 times/);
  assert.match(judgeI([[90]], [[30, 2]])[0], /90 RevenantTracerSmoke/, "3 times, a double");
  assert.deepEqual(judgeI([[0]], [[0, 2]]), [], "the server's own fault, judged there");
  assert.deepEqual(judgeI([[0]], []), []);
  assert.deepEqual(judgeI([], [[30, 2]]), ["I: logged nothing"]);
});

test("netmirrorworld's part I fails a client sent the smoke it makes itself", () => {
  assert.equal(SMOKE_LIFE, 20, "PUFF ABABC 4");
  const log = "[snap] cosmetic events: 3 received (0 blood), 3 copies (0 plain) | x\n"
    + "[snap] events: 9 applied\n[snap] cosmetic events: 12 received (1 blood), 12 copies\n";
  assert.equal(eventsReceived(log), 15);
  assert.equal(eventsReceived(undefined), 0);
  assert.deepEqual(judgeIEvents(0, [[600, 2]]), []);
  assert.deepEqual(judgeIEvents(14, [[600, 2]]), [], "under half the 30 spawns: strays");
  assert.match(judgeIEvents(15, [[600, 2]])[0],
    /15 cosmetic events reached this client while the tracers smoked, against the 30 or more/);
  assert.match(judgeIEvents(31, [[600, 2]])[0], /31 cosmetic events/, "a double, one a spawn");
  assert.deepEqual(judgeIEvents(50, [[0, 2]]), [], "no smoke on the server, judged there");
  assert.deepEqual(judgeIEvents(50, []), []);
});

test("netmirrorworld's part I fails on the server when a tracer went or none smoked", () => {
  assert.deepEqual(judgeIServer([[600, 2]]), []);
  assert.deepEqual(judgeIServer([]), ["I: the server logged no smoke count"]);
  assert.deepEqual(judgeIServer([[0, 1]]),
    ["I: 1 of the 2 tracers lasted the window on the server"]);
  assert.deepEqual(judgeIServer([[0, 2]]), ["I: the tracers made no smoke on the server (0)"]);
});

test("netmirrorworld judges part D by what the server runs under a --matrix setting", () => {
  const laid = withEverySideCvars({ configs: CONFIGS },
    { fua_snap_nolegacy: "3", fua_snap_cosmetic_events: "0" }).configs;
  const own2 = laid.find((c) => c.name === "level2-lan");
  assert.equal(serverLevel(CONFIGS.find((c) => c.name === "level2-lan")), 2);
  assert.equal(serverLevel(own2), 3);
  assert.deepEqual(CONFIGS.map(clientStats), [0, 0, 0, 0]);
  const stats = withEverySideCvars({ configs: CONFIGS }, { fua_snap_stats: "5" }).configs;
  assert.deepEqual(stats.map(clientStats), [5, 5, 5, 5], "parts D and I give a matrix's back");
  assert.equal(serverEvents(own2), 0);
  assert.deepEqual(laid.map(serverLevel), [3, 3, 3, 3]);
});

test("netmirrorworld's barrels sit in part C's area, those read later clear of the lane's fire",
  () => {
    for (const [x, y] of BARRELS)
      assert.ok(Math.hypot(x - AREA[0], y - AREA[1]) <= AREA[3], `${x}, ${y}`);
    const at = (tid) => BARRELS.find((b) => b[2] === tid);
    const degrees = (u, v) => Math.acos((u[0] * v[0] + u[1] * v[1])
      / Math.hypot(...u) / Math.hypot(...v)) * 180 / Math.PI;
    for (const [tid, least] of [[TID.a, 30], [TID.removed, 30], [TID.b, B_OFF]]) {
      const [bx, by] = at(tid);
      for (const zx of ZOMBIES) {
        const off = degrees([SHOOTER_X - zx, 0], [bx - zx, by - SHOOTER_Y]);
        assert.ok(off >= least, `tid ${tid} ${off.toFixed(1)} degrees off the zombieman at ${zx}`);
      }
    }
    assert.equal(at(TID.b)[1], LANE.y, "barrel b on part D's lane");
    const [bx, by] = at(TID.b), [ex, ey] = at(TID.removed);
    assert.ok(Math.max(Math.abs(bx - ex), Math.abs(by - ey)) > BLAST_REACH,
      "barrel b's blast short of part E's");
  });

test("netmirrorworld's part J wants trail on a client after the seeker's launcher went", () => {
  assert.deepEqual(judgeJ([[12, 30]]), []);
  assert.deepEqual(judgeJ([]), ["J: logged nothing"]);
  assert.match(judgeJ([[12, 12]])[0],
    /no MwTrail on this client in the 140 tics after the seeker's launcher went \(12 before/);
  assert.match(judgeJ([[0, 0]])[0], /0 before, 0 after/);
});

test("netmirrorworld's part K wants no ball trail stacked where a ball stopped", () => {
  const trail = (x, y) => ({ c: "MwBallTrail", x, y });
  // [Kaori-Chani] Each lane's flight, a trail a tic from the launcher to the block, then n more
  // at the last one's place.
  const flight = ([sx, sy], n = 0) => [
    ...Array.from({ length: (sx - K_BLOCK_X) / K_SPEED },
      (_, k) => trail(sx - k * K_SPEED, sy + 0.4)),
    ...Array.from({ length: n }, () => trail(K_BLOCK_X + K_SPEED, sy + 0.4))];
  const lanes = [...flight(K_A), ...flight(K_B), ...flight(K_C)];
  assert.deepEqual(judgeK(lanes), []);
  // [Kaori-Chani] A catch-up frame's stack of 2 in flight, or now and then 3, passes.
  assert.deepEqual(judgeK([...lanes, trail(1000, K_A[1] + 0.4), trail(900, K_B[1] + 0.4),
    trail(900, K_B[1] + 0.4)]), []);
  assert.deepEqual(judgeK([...flight(K_A), ...flight(K_B), ...flight(K_C, K_STACK_MAX)]),
    [`K: 4 MwBallTrail at x 404 in ball C's lane, not 3 at most (its trail from x 1400 to 404,`
      + " the ball gone)"]);
  assert.deepEqual(judgeK([...flight(K_A, 5), ...flight(K_C),
    { c: "MwBall", x: 410.04, y: K_A[1] }]), [
    "K: 6 MwBallTrail at x 404 in ball A's lane, not 3 at most (its trail from x 1400 to 404,"
      + " the ball drawn at x 410)", "K: no MwBallTrail in ball B's lane"]);
  // [Kaori-Chani] Ball D may lay nothing, held, but not its first frame's tics at its stop.
  assert.deepEqual(judgeK([...lanes, ...Array.from({ length: 5 }, () => trail(420, K_D[1]))]),
    ["K: 5 MwBallTrail at x 420 in ball D's lane, not 3 at most (its trail from x 420 to 420,"
      + " the ball gone)"]);
  assert.deepEqual(judgeK([...lanes, trail(438, K_D[1]), trail(434, K_D[1])]), []);
  // [Kaori-Chani] A fourth trail K_STACK from three is a stack, and a bit further off is not.
  const four = (gap) => [...lanes, trail(1500, K_A[1]), trail(1500, K_A[1]), trail(1500, K_A[1]),
    trail(1500 + gap, K_A[1])];
  assert.equal(judgeK(four(K_STACK)).length, 1);
  assert.deepEqual(judgeK(four(K_STACK + 0.1)), []);
  assert.deepEqual(judgeK([]), ["K: no MwBallTrail in ball A's lane",
    "K: no MwBallTrail in ball B's lane", "K: no MwBallTrail in ball C's lane"]);
  const line = (n) => `[snap] missile target: resolved at enter 1, late 0, never 0 | fell back 0`
    + ` | a missile action with nothing to aim at that would spawn: missile caster ${n}, other 0`;
  assert.equal(castersOf(`${line(3)}\nx\n${line(5)}\n`), 8);
  assert.equal(castersOf(undefined), 0);
  assert.equal(gameThreadOn('"fua_gamethread" is "true"'), true);
  assert.equal(gameThreadOn('"fua_gamethread" is "false"'), false);
  assert.equal(gameThreadOn(undefined), null);
});

test("netmirrorworld's balls fly clear of everything an earlier part places", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER, TRACER_SPOT,
    ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  for (const [sx, sy] of [K_A, K_B, K_C, K_D])
    for (const [x, y] of things)
      assert.ok((x < K_BLOCK_X - 64) || (x > sx + 64) || (Math.abs(y - sy) > 64),
        `${x}, ${y} in ${sx}, ${sy}'s path`);
  assert.ok(Math.hypot(K_BLOCK_X - SHOOTER_X, K_A[1] - SHOOTER_Y) < 500, "near the players");
  assert.ok(Math.hypot(K_D[0] - SHOOTER_X, K_D[1] - SHOOTER_Y) < 500, "D near the players");
});

test("netmirrorworld's part L wants the retagged post by its new TID alone", () => {
  assert.deepEqual(judgeL([[1, 0]]), []);
  assert.deepEqual(judgeL([]), ["L: logged nothing"]);
  assert.deepEqual(judgeL([[0, 0]]), ["L: the retagged post counted 0 by its new TID, not 1"]);
  assert.deepEqual(judgeL([[0, 1]]), ["L: the retagged post counted 0 by its new TID, not 1",
    "L: the retagged post counted 1 by its old TID, not 0"]);
});

test("netmirrorworld's part L post stands clear of every other part's things and paths", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER, TRACER_SPOT, J_SPOT,
    ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  for (const [x, y] of things)
    assert.ok(Math.hypot(x - L_SPOT[0], y - L_SPOT[1]) > 64, `${x}, ${y}`);
  assert.ok(Math.abs(L_SPOT[1] - J_SPOT[1]) > 64, "off the seeker's lane");
  for (const [, y] of [K_A, K_B, K_C, K_D])
    assert.ok(Math.abs(L_SPOT[1] - y) > 64, "off the balls' lanes");
});

test("netmirrorworld's part M wants the args the second SetThingSpecial left", () => {
  assert.deepEqual(judgeM([[22, 33, -44]]), []);
  assert.deepEqual(judgeM([]), ["M: logged nothing"]);
  assert.deepEqual(judgeM([[11, 0, 0]]), ["M: the post's args read 11,0,0, not 22,33,-44"]);
  assert.deepEqual(judgeM([[0, 0, 0]]), ["M: the post's args read 0,0,0, not 22,33,-44"]);
});

test("netmirrorworld's part M post stands clear of every other part's things and paths", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER, TRACER_SPOT, J_SPOT, L_SPOT,
    ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  for (const [x, y] of things)
    assert.ok(Math.hypot(x - M_SPOT[0], y - M_SPOT[1]) > 64, `${x}, ${y}`);
  assert.ok(Math.abs(M_SPOT[1] - J_SPOT[1]) > 64, "off the seeker's lane");
  for (const [, y] of [K_A, K_B, K_D])
    assert.ok(Math.abs(M_SPOT[1] - y) > 64, "off the balls' lanes");
});

test("netmirrorworld's part N wants the post gone by every route on its remover alone", () => {
  assert.deepEqual(judgeN([[0, 0, 0, 0, 0, 0]], 0, true, "after"), []);
  assert.deepEqual(judgeN([[1, 1, 1, 1, 1, 0]], 1, false, "after"), []);
  assert.deepEqual(judgeN([], 0, true, "after"), ["N: logged nothing after"]);
  assert.deepEqual(judgeN([[1, 1, 1, 1, 1, 0]], 1, true, "after"), ["N: after the post read"
    + " TID 1, class 1, handle 1, class query 1, trace 1, bridge 1, not 0 each"]);
  assert.deepEqual(judgeN([[0, 0, 0, 0, 0, 0]], 1, true, "after"), ["N: after the post read"
    + " TID 0, class 0, handle 0, class query 0, trace 0, bridge 1, not 0 each"]);
  assert.deepEqual(judgeN([[0, 0, 0, 0, 0, 5]], 0, true, "after"),
    ["N: after the handle kept before its removal read valid"]);
  assert.deepEqual(judgeN([[1, 1, 1, 1, 0, 0]], 1, false, "after"), ["N: after the post read"
    + " TID 1, class 1, handle 1, class query 1, trace 0, bridge 1, not 1 each"]);
});

test("netmirrorworld's part N wants a handle before the removal and none of the post after", () => {
  assert.deepEqual(judgeNRemove([[refOf(7), 0]]), []);
  assert.equal(judgeNRemove([[-7, 0]]).length, 1);
  assert.deepEqual(judgeNRemove([]), ["N: the removing script logged nothing"]);
  assert.deepEqual(judgeNRemove([[0, 1]]), ["N: the removing client's handle to the post was 0",
    "N: the post counted 1 by its TID right after its removal"]);
});

test("netmirrorworld's part N wants the server's post there and hurt after its shake", () => {
  assert.deepEqual(judgeNServer([[1, 999986]]), []);
  assert.deepEqual(judgeNServer([]), ["N: the server logged nothing after its shake"]);
  assert.deepEqual(judgeNServer([[0, 0]]),
    ["N: the server's post counted 0 at health 0 after its shake"]);
  assert.deepEqual(judgeNServer([[1, 1000000]]),
    ["N: the server's post counted 1 at health 1000000 after its shake"]);
});

test("netmirrorworld's part N post and its trace stand clear of every other part's things", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER, TRACER_SPOT, J_SPOT, L_SPOT,
    M_SPOT, ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  for (const [x, y] of things) {
    assert.ok(Math.hypot(x - N_SPOT[0], y - N_SPOT[1]) > 64, `${x}, ${y}`);
    const onTrace = Math.abs(y - N_SPOT[1]) < 32
      && x > N_SPOT[0] - N_TRACE / 2 - 32 && x < N_SPOT[0] + N_TRACE / 2 + 32;
    assert.ok(!onTrace, `${x}, ${y} on the trace`);
  }
  assert.ok(N_SHIFT < N_TRACE / 2, "the shaken post stays on the trace");
  assert.ok(Math.abs(N_SPOT[1] - J_SPOT[1]) > 64, "off the seeker's lane");
  for (const [, y] of [K_A, K_B, K_D])
    assert.ok(Math.abs(N_SPOT[1] - y) > 64, "off the balls' lanes");
});

test("netmirrorworld's seeker flies clear of everything an earlier part places", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER, TRACER_SPOT,
    ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  const end = J_SPOT[0] + J_SPEED * (J_LEAD + J_TICS + 35);
  for (const [x, y] of things) {
    const nx = Math.min(Math.max(x, J_SPOT[0]), end);
    assert.ok(Math.hypot(x - nx, y - J_SPOT[1]) > 64, `${x}, ${y}`);
  }
});

test("netmirrorworld's tracers stand clear of everything an earlier part places", () => {
  const things = [B_SPOT, ...BARRELS, LANE_BARREL, VICTIM, SPARKER,
    ...ZOMBIES.map((x) => [x, SHOOTER_Y])];
  for (const [x, y] of things)
    assert.ok(Math.hypot(x - TRACER_SPOT[0], y - TRACER_SPOT[1]) > 64, `${x}, ${y}`);
});

test("netmirrorworld's pistol part wants every shot traced and the same monster hit", () => {
  const hit = (i) => (i < 3 ? 70 : -1);
  const agreeing = Array.from({ length: SHOTS }, (_, n) => ({ n, server: hit(n), client: hit(n) }));
  assert.deepEqual(judgeShots(agreeing, 0.9), []);
  const blind = agreeing.map((s) => ({ ...s, client: -1 }));
  assert.match(judgeShots(blind, 0.9).join(), /hit the same on 0 of the server's 3/);
  const allMissed = agreeing.map((s) => ({ ...s, server: -1, client: -1 }));
  assert.deepEqual(judgeShots(allMissed, 0.9), ["D: the server's shots hit no zombieman"]);
  const untraced = agreeing.map((s) => ({ ...s, client: null }));
  assert.match(judgeShots(untraced, 0.9).join(), /traced 0 of 8/);
});

test("netmirrorworld sums the shooter's shots and blood lines", () => {
  const line = (p, pm, d, dm) => `[snap] shots: 3 traced, 2 hit an actor (1 a mirror) | ${p} puffs`
    + ` predicted on actors (${pm} on mirrors) | 4 server puffs | ${d} doubles (${dm} on mirrors)`;
  const blood = "[snap] blood: 3 to mirror, 1 legacy, 0 LOST";
  const log = [line(1, 1, 0, 0), "x", line(1, 1, 1, 1), blood];
  const t = shotTotals(log.join("\n"));
  assert.deepEqual([t.lines, t.traced, t.hitMirror, t.predicted, t.doublesMirror, t.serverPuffs],
    [2, 6, 2, 2, 1, 8]);
  assert.deepEqual([t.bloodMirror, t.bloodLegacy], [3, 1]);
  assert.deepEqual(shotTotals(undefined).lines, 0);
});

test("netmirrorworld's lane wants plain puffs never doubled and every sound puff doubled", () => {
  const shot = (p, pm, d, dm) => ({ lines: 1, predicted: p, predictedMirror: pm, doubles: d,
    doublesMirror: dm });
  const at3 = { plain: shot(1, 1, 0, 0), sound: shot(1, 1, 1, 1),
    zombies: { bloodMirror: 3, bloodLegacy: 0 } };
  assert.deepEqual(judgePuffs(at3, 3), []);
  const burst = { ...at3, plain: shot(3, 3, 0, 0), sound: shot(2, 2, 2, 2) };
  assert.deepEqual(judgePuffs(burst, 3), []);
  const at2 = { plain: shot(1, 0, 0, 0), sound: shot(1, 0, 1, 0),
    zombies: { bloodMirror: 0, bloodLegacy: 3 } };
  assert.deepEqual(judgePuffs(at2, 2), []);
  assert.match(judgePuffs({ ...at3, plain: shot(1, 1, 1, 1) }, 3).join(), /plain puff doubled 1/);
  assert.match(judgePuffs({ ...at3, sound: shot(2, 2, 1, 1) }, 3).join(), /doubled 1 of 2 times/);
  assert.match(judgePuffs({ ...at2, sound: shot(2, 0, 1, 0) }, 2).join(), /doubled 1 of 2 times/);
  const offMirror = judgePuffs({ ...at3, sound: shot(1, 1, 1, 0) }, 3).join();
  assert.match(offMirror, /0 of the sound doubles were on mirrors, not 1/);
  const onMirror = judgePuffs({ ...at2, sound: shot(1, 0, 1, 1) }, 2).join();
  assert.match(onMirror, /1 of the sound doubles were on mirrors, not 0/);
  const unlinked = { ...at3, plain: shot(0, 0, 0, 0), sound: shot(0, 0, 0, 0) };
  assert.equal(judgePuffs(unlinked, 3).length, 2);
  assert.match(judgePuffs(at2, 3).join(), /0 of the plain puffs were on mirrors, not 1/);
  const silent = { plain: shot(0, 0, 0, 0), sound: shot(0, 0, 0, 0), zombies: {} };
  silent.plain.lines = silent.sound.lines = 0;
  assert.deepEqual(judgePuffs(silent, 3), ["D: the shooter printed no [snap] shots line"]);
  assert.match(judgePuffs({ ...at3, zombies: { bloodMirror: 0 } }, 3).join(), /zombieman's mirror/);
});

test("netmirrorworld's lane with events on wants no sound double and blood only as events", () => {
  const shot = (p, pm, d, dm) => ({ lines: 1, predicted: p, predictedMirror: pm, doubles: d,
    doublesMirror: dm });
  const routed = { plain: shot(1, 1, 0, 0), sound: shot(1, 1, 0, 0),
    zombies: { bloodMirror: 0, bloodLegacy: 0, events: 6 } };
  assert.deepEqual(judgePuffs(routed, 3, 2), []);
  assert.match(judgePuffs({ ...routed, sound: shot(1, 1, 1, 1) }, 3, 2).join(),
    /sound puff doubled 1 of 1 times, not 0/);
  assert.match(judgePuffs({ ...routed, plain: shot(1, 1, 1, 1) }, 3, 2).join(),
    /plain puff doubled 1/);
  assert.deepEqual(judgeRouted(routed.sound, { bloodMirror: 2, bloodLegacy: 1, events: 6 }),
    ["D: 3 server blood came the old way, not as events"]);
  assert.deepEqual(judgeRouted(routed.sound, { bloodMirror: 0, bloodLegacy: 0, events: 0 }),
    ["D: no cosmetic event reached the shooter at the zombiemen"]);
  assert.match(judgePuffs(routed, 3, 0).join(), /doubled 0 of 1 times/);
});

test("part K's ball ids are each lane's ball's, a trail's never, 0 for a lane with none", () => {
  const row = (c, y, netid) => ({ c, x: 1400, y, netid });
  assert.deepEqual(kBallIds([row("MwBall", K_A[1], 108), row("MwBallTrail", K_B[1], 120),
    row("MwBallLoop", K_B[1] + 10, 111), row("MwBall", K_D[1], 117)]), [108, 111, 0, 117]);
  assert.deepEqual(kBallIds([]), [0, 0, 0, 0]);
});
