// [MGOOOOOO] netturnruns' lanes and its judges of the way each effect points and of the view a monster may not turn.
import test from "node:test";
import assert from "node:assert/strict";
import { COLUMNS, COUNT, DECORATE, FRESH, KILLED, KILLS, KILL_DY, KILL_OUT, KILL_RAY, KILL_SAID, LANES, LANE_X, LEAD, LOOKER, OUT, PUFF, RAY, RAY_SAID, ROUNDS, STEP, buildTurnRunsPk3, clientFaults, killFaults, serverFaults, statesOf, viewFaults, waysOf } from "../scenarios/netturnruns.mjs";

// [MGOOOOOO] One effect a round in each lane, a round's pointing `way(round, lane)` degrees.
const rows = (cls, way) => LANES.flatMap((l) => Array.from({ length: ROUNDS }, (_, i) => {
  const a = (way(i, l) * Math.PI) / 180, d = OUT + STEP * i;
  return { c: cls, x: LANE_X + d * Math.cos(a), y: l.y + d * Math.sin(a) };
}));
const turned = (i) => 45 * (i + 1), said = rows(RAY_SAID, turned);

test("each lane makes its effects in every round, and names only labels it has", () => {
  for (const l of LANES) {
    const states = statesOf(l), text = states.join("\n");
    assert.equal(text.split(`"${LEAD}"`).length - 1, l.bare ? 0 : ROUNDS, l.name);
    assert.equal(text.split(`"${RAY}"`).length - 1, ROUNDS * (l.jump ? 2 : 1));
    for (const [, label] of text.matchAll(/(?:Goto |")((?:Round|Other)\d+)/g)) assert.ok(states.includes(`${label}:`), `${l.name} has no ${label}`);
    assert.ok(DECORATE.includes(`actor ${l.actor}\n`));
  }
  // [MGOOOOOO] What no client is told: a value nothing else reads and an item's amount, each set as a round rests.
  for (const l of LANES.filter((x) => x.rest)) assert.equal(statesOf(l).filter((s) => s.endsWith(l.rest)).length, ROUNDS, l.name);
  assert.ok(DECORATE.includes(`actor ${COUNT} : Inventory`));
  assert.ok(DECORATE.includes(`actor ${LOOKER}\n`) && buildTurnRunsPk3().toString("latin1").includes("decorate.txt"));
});

test("an effect is told by its lane and round, and the server's lanes must all turn", () => {
  assert.deepEqual(waysOf(said, LANES[1], RAY_SAID)[1].map(Math.round), [90]);
  assert.deepEqual(waysOf(undefined, LANES[0], RAY_SAID).flat(), []);
  assert.deepEqual(serverFaults(said), []);
  assert.match(serverFaults(said.slice(1))[0], /^its jump lane made an effect in 15 of 16 rounds/);
  assert.match(serverFaults(rows(RAY_SAID, () => 0))[0], /^its jump lane never turned/);
});

test("a client's effect after a turn points the server's way, and one ahead of it the way before or after", () => {
  const lead = rows(LEAD, turned), ray = rows(RAY, turned);
  assert.deepEqual(clientFaults([...ray, ...lead], said), []);
  assert.deepEqual(clientFaults([...ray, ...rows(LEAD, (i) => 45 * i)], said), []);
  const off = clientFaults([...rows(RAY, (i, l) => turned(i) + (l === LANES[0] && i < 3 ? 90 : 0)), ...rows(LEAD, (i, l) => turned(i) + (l === LANES[1] && i === 2 ? 45 : 0))], said);
  assert.deepEqual(off, ["its jump lane's effects after a turn point off the server's way in 3 of 16 rounds, by up to 90 degrees, not 0",
    "its straight lane's effects ahead of a turn point off the server's way in 1 of 16 rounds, by up to 45 degrees, not 0"]);
  assert.deepEqual(clientFaults([...ray.slice(1), ray[1], ...lead], said), ["its jump lane's effects after a turn are 0 in round 1, 2 in round 2, not 1"]);
});

test("a killed or a new one's effects point as the server's own", () => {
  // [MGOOOOOO] Each column's effects `ways` degrees off, but the first one's `odd`.
  const column = (cls, x, ways, odd = ways) => Array.from({ length: KILLS }, (_, k) => (k ? ways : odd).map((a) => ({ c: cls, x: x + KILL_OUT * Math.cos((a * Math.PI) / 180), y: 640 + KILL_DY * k + KILL_OUT * Math.sin((a * Math.PI) / 180) }))).flat();
  const all = (cls, ways, odd) => COLUMNS.flatMap(([, x]) => column(cls, x, ways, odd)), said = all(KILL_SAID, [0, 90]);
  assert.deepEqual(killFaults(all(KILL_RAY, [0, 90]), said), []);
  assert.deepEqual(killFaults(all(KILL_RAY, [0, 90], [0, 270]), said), COLUMNS.map(([name]) => `the effects of 1 of ${KILLS} ${name} ones point "0 270" for "0 90" degrees`));
  assert.deepEqual(killFaults([], all(KILL_SAID, [0])), COLUMNS.map(([name]) => `the ${name} ones made too few effects on the server, so nothing was judged`));
  assert.ok([KILLED, FRESH].every((c) => DECORATE.includes(`actor ${c}\n`)));
});

test("a view the monster turned, or its effect made twice, is a fault", () => {
  const own = (angle) => ({ player: 0, angle }), puff = { c: PUFF };
  assert.deepEqual(viewFaults([own(180)], [own(180), puff], 0), []);
  assert.deepEqual(viewFaults([own(180)], [own(0), puff, puff], 0), ["it made 2 of the monster's effects, not 1", "its own view went from 180 to 0 degrees when the monster turned its target, and should stay"]);
});
