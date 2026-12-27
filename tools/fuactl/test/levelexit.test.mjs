// [Doruk-Aksoy] The levelexit scenario's maps, log reading and judging, and its launches with the engine stood in for.
import test from "node:test";
import assert from "node:assert/strict";
import { arrivalFaults, bossTid, buildLevelExitPk3, buildRooms, compareLevelExit, DECORATE, DOOM_ROOMS, HEXEN_ROOMS, KIND, mapinfo, reportFaults, reports, resumes, roomFaults, ROOMS, RUNS, SOURCE } from "../scenarios/levelexit.mjs";

const line = (o = {}) => {
  const f = { kind: 0, source: 0, held: 0, position: 0, flags: 0, skill: -1, line: -1, player: 0, tid: 0, map: "MAP02", ...o };
  return `zxexit kind ${f.kind} source ${f.source} held ${f.held} position ${f.position} flags ${f.flags} skill ${f.skill} line ${f.line} player ${f.player} tid ${f.tid} map <${f.map}>`;
};

test("each room's exit line is the one its special is on", () => {
  for (const rooms of [ROOMS, DOOM_ROOMS, HEXEN_ROOMS]) {
    const { map, lines } = buildRooms(rooms);
    rooms.forEach((r, i) => {
      if (r.wall || r.across) assert.equal(map.lines[lines[i]].special, (r.wall || r.across).special, r.name);
      else assert.equal(lines[i], -1, r.name);
      if (r.boss) assert.ok(map.things.some((t) => t.id === bossTid(i) && t.type === r.boss), r.name);
    });
  }
});

test("every kind and source the engine can report in single player has a room", () => {
  const has = (key, value) => ROOMS.some((r) => r.want[key] === value);
  for (const k of Object.values(KIND)) assert.ok(has("kind", k), `kind ${k}`);
  for (const s of Object.values(SOURCE)) assert.ok(has("source", s), `source ${s}`);
});

test("the pk3 holds the key and the library only when asked for", () => {
  assert.match(mapinfo(true), /fua_levelexitevents = true/);
  assert.doesNotMatch(mapinfo(false), /gameinfo/);
  assert.ok(buildLevelExitPk3().includes("LOADACS.txt"));
  assert.ok(!buildLevelExitPk3({ events: false }).includes("LOADACS.txt"));
  assert.match(DECORATE, /A_BrainDie/);
});

test("reports and resumes read what the fixture logs", () => {
  const got = reports(`x\n${line({ kind: 2, line: 7, map: "" })}\n${line()}`);
  assert.equal(got.length, 2);
  assert.deepEqual([got[0].kind, got[0].line, got[0].map], [2, 7, ""]);
  assert.equal(reports(line(), "zxinfo").length, 0);
  assert.deepEqual(resumes("zxresume 1\nzxresume 0"), [1, 0]);
});

test("a report is judged fact by fact, unnamed ones at a plain exit's values", () => {
  const [got] = reports(line());
  assert.deepEqual(reportFaults("r", got, { kind: 0, map: "MAP02" }), []);
  assert.deepEqual(reportFaults("r", got, { kind: 1, map: "MAP02" }), ["r: kind 0, not 1"]);
  assert.deepEqual(reportFaults("r", undefined, {}), ["r: no event"]);
  assert.equal(reportFaults("r", reports(line({ skill: 2 }))[0], { kind: 0, map: "MAP02" }).length, 1);
});

test("a room fires one event, a floor one a tic, and a mismatch in the event is a fault", () => {
  const want = { kind: 0, map: "MAP02" };
  assert.deepEqual(roomFaults({ name: "r" }, line(), want), []);
  assert.equal(roomFaults({ name: "r" }, `${line()}\n${line()}`, want).length, 1);
  assert.equal(roomFaults({ name: "r", everyTic: true }, line(), want).length, 1);
  assert.deepEqual(roomFaults({ name: "r", everyTic: true }, `${line()}\n${line()}`, want), []);
  assert.equal(roomFaults({ name: "r" }, `${line()}\nzxwrong`, want).length, 1);
});

test("an arrival is judged by what was wanted of it", () => {
  assert.deepEqual(arrivalFaults("a", { map: "MAP02", x: 128 }, { map: "MAP02" }), []);
  assert.deepEqual(arrivalFaults("a", { map: "MAP02", x: 128 }, { x: 384 }), ["a: arrived with x 128, not 384"]);
  assert.deepEqual(arrivalFaults("a", { x: 400 }, { x: 384 }), []);
  assert.equal(arrivalFaults("a", { x: NaN }, { x: 384 }).length, 1);
});

test("each launch asked for fails by its own line when the engine does not start, and is stopped when it did", async () => {
  const stopped = [];
  const none = await compareLevelExit({ configs: [{ name: "floors" }] }, { launch: async () => { throw new Error("no engine"); } });
  assert.deepEqual([none.failed, none.lines], [1, ["FAIL floors: no engine"]]);
  const lost = await compareLevelExit({ configs: [{ name: "keyoff" }] }, { launch: async () => ({ pid: 1 }), connect: async () => { throw new Error("no bridge"); }, stop: async (i) => stopped.push(i.pid), readLog: () => "one\ntwo" });
  assert.deepEqual([lost.failed, stopped], [1, [1]]);
  assert.deepEqual(lost.lines, ["FAIL keyoff: no bridge (state no bridge; log ends one | two)"]);
  assert.equal(new Set(RUNS.map((r) => r.name)).size, RUNS.length);
});
