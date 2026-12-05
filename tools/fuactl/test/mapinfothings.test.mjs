import { test } from "node:test";
import assert from "node:assert/strict";
import { THINGS, SKILL_RUNS, STEPS, MAPINFO, buildPk3, sections, probes, judgeLog, uzdoomChain, runInUzdoom } from "../scenarios/mapinfothings.mjs";

const probeLog = (tid, values) => `zxed\n${tid}\n${values.join("\n")}\n`;
const sound = "zx/long at (1.0, 2.0, 3.0), channel 2, flags 0x0\n";

// [Doruk-Aksoy] A log as UZDoom's or a fixed build's would read.
function goodLog() {
  let text = THINGS.filter((t) => t.want).map((t) => probeLog(t.tid, t.want)).join("") + "0 sounds playing\n";
  for (const r of SKILL_RUNS) text += `zxmark ${r.name}\n` + r.want.map((tid) => probeLog(tid, [0, 0, 0, 0, 0, 0])).join("");
  return text + "zxmark orphan\n" + sound + "1 sounds playing\n";
}

test("a log is split at its marks, MAP01's first", () => {
  const s = sections("a\nzxmark multi\nb\nzxmark orphan\r\nc\n");
  assert.equal(s.things, "a\n");
  assert.equal(s.multi.trim(), "b");
  assert.equal(s.orphan.trim(), "c");
});

test("a probe's lines read as its special and args by tid, negative ones too", () => {
  assert.deepEqual(probes(probeLog(4, [80, -1, 2, 3, 4, 5]) + "zxed\n7\n1\n"), { 4: [80, -1, 2, 3, 4, 5] });
  assert.deepEqual(probes(undefined), {});
});

test("the log of a build that reads MAPINFO as UZDoom does passes", () => {
  assert.deepEqual(judgeLog(goodLog()), []);
  // [Doruk-Aksoy] UZDoom runs with -nosound and lists no channel, so its side leaves the sounds unjudged.
  const silent = goodLog().replace(/^zx\/long at .*\n/gm, "");
  assert.deepEqual(judgeLog(silent, { sounds: false }), []);
  assert.equal(judgeLog(silent).length, 1);
});

test("each way an old build differs is named", () => {
  const bad = goodLog().replace(probeLog(1, [0, 1, 2, 3, 4, 5]), probeLog(1, [0, 1, 3, 5, 0, 0])).replace(probeLog(4, [80, 1, 1, 1, 1, 1]), "")
    .replace("0 sounds playing\n", sound) + sound;
  const faults = judgeLog(bad.replace("zxmark multi\n" + probeLog(21, [0, 0, 0, 0, 0, 0]), "zxmark multi\n"));
  assert.ok(faults.some((f) => f.startsWith("every arg in order: special and args 0 1 3 5 0 0")), faults.join("\n"));
  assert.ok(faults.includes("noskillflags on no skill: never spawned"));
  assert.ok(faults.includes("compat_soundcutoff left 1 sound playing"));
  assert.ok(faults.includes("skill multi spawned 22,23, not 21,22,23"));
  assert.ok(faults.includes("without compat_soundcutoff 2 sounds played on, not 1"));
  assert.ok(judgeLog(probeLog(5, [80, 2, 2, 2, 2, 2])).includes("a plain entry on no skill: spawned"));
  assert.ok(judgeLog("").includes("no coop run"));
});

test("both engines run the same steps, and the pk3 carries the MAPINFO and its sound", () => {
  const chain = uzdoomChain();
  for (const s of STEPS) for (const c of [`echo zxmark ${s.mark}`, ...s.commands]) assert.ok(chain.includes(c), c);
  assert.ok(chain.endsWith("quit"));
  const buf = buildPk3();
  for (const name of ["mapinfo.txt", "sndinfo.txt", "sounds/zxlong.wav", "maps/MAP03.wad"]) assert.ok(buf.includes(name), name);
  assert.ok(buf.includes(Buffer.from(MAPINFO, "latin1")));
});

test("the UZDoom run judges what UZDoom logged", () => {
  let asked = null;
  const r = runInUzdoom({ run: (o) => { asked = o; return goodLog(); } });
  assert.equal(r.failed, 0, r.line);
  assert.equal(asked.map, "MAP01");
  assert.ok(asked.pk3.endsWith("mapinfothings.pk3"));
  assert.equal(runInUzdoom({ run: () => "" }).failed, 1);
});

test("sim.tic's readings are judged against GAMEINFO and both defaultmaps", async () => {
  const { judgeTics, MOVES, BRIGHTFOG } = await import("../scenarios/mapinfothings.mjs");
  const good = { things: { ...MOVES, mapbrightfog: BRIGHTFOG.things }, orphan: { mapbrightfog: BRIGHTFOG.orphan } };
  assert.deepEqual(judgeTics(good), []);
  assert.deepEqual(judgeTics({}), ["sim.tic never read"]);
  const old = judgeTics({ things: { forwardmove: [25, 50], sidemove: [24, 40], mapbrightfog: 0 }, orphan: { mapbrightfog: 0 } });
  assert.deepEqual(old, ["forwardmove 25,50, not 32,64", "sidemove 24,40, not 28,56", "things's map brightfog 0, not 1", "orphan's map brightfog 0, not -1"]);
});
