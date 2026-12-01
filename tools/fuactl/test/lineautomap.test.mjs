import { test } from "node:test";
import assert from "node:assert/strict";
import { LINES, ML, HUM, SNDSEQ, BARREL_TID, LINE_INDICES, buildAutomapMap, buildScripts, buildAutomapWad, humming, judgeLines, readLines }
  from "../scenarios/lineautomap.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("each automap special has a test line in the closed room, and a barrel runs 281, 282 and 283", () => {
  const { map, indices } = buildAutomapMap();
  assert.deepEqual(indices, LINE_INDICES);
  assert.deepEqual(LINES.map((l) => map.lines[indices[LINES.indexOf(l)]].id), LINES.map((l) => l.id));
  assert.equal(map.lines[indices[0]].dontdraw, true);
  assert.equal(map.lines[indices[2]].mapped, true);
  const barrels = map.things.filter((t) => t.id === BARREL_TID).map((t) => t.special);
  for (const n of [281, 282, 283]) assert.ok(barrels.includes(n), `${n}`);
  assert.ok(map.lines.some((l) => l.special === SPECIAL.Polyobj_StartLine && l.arg2 === 9));
  assert.match(SNDSEQ, /door 9/);
  const [turn, kill] = buildScripts();
  assert.ok(turn.code.includes(SPECIAL.Polyobj_RotateLeft) && turn.code.includes(255));
  assert.ok(kill.code.includes(SPECIAL.Thing_Damage) && kill.code.includes(BARREL_TID));
  assert.ok(buildAutomapWad().length > 0);
});

test("the hum is read from listsoundchannels, and each line is held to its flags, style and mapped bit", async () => {
  assert.equal(humming(`${HUM} at (1.00000, 2.00000, 3.00000), channel 0, flags 0x0\n1 sounds playing`), true);
  assert.equal(humming("1 sounds playing"), false);
  const rows = LINES.map((l) => ({ flags: l.flags, automapStyle: l.style, mapped: l.mapped }));
  assert.deepEqual(judgeLines(rows), []);
  const wrong = rows.map((r) => ({ ...r }));
  wrong[0].flags = ML.DONTDRAW;
  wrong[1].automapStyle = 0;
  wrong[2].mapped = 1;
  const faults = judgeLines(wrong).join();
  assert.match(faults, /made secret, revealed and mapped: automap flags 128, not 1073741856/);
  assert.match(faults, /secret wall style: style 0, not 7/);
  assert.match(faults, /unmapped: mapped 1, not 0/);
  assert.deepEqual(judgeLines(wrong.map((r, k) => (k === 2 ? r : rows[k])), { mapped: false }), []);
  assert.match(judgeLines([null, ...rows.slice(1)]).join(), /no row/);
  const read = await readLines({ rpc: async (cmd, args) => ({ lines: [{ i: args.first }] }) });
  assert.deepEqual(read.map((r) => r.i), LINE_INDICES);
  assert.deepEqual(await readLines({ rpc: async () => { throw new Error("down"); } }), LINES.map(() => null));
});

test("the netgame: clients hum before the stop and not after, every machine takes the flags and style, a late joiner its own mapped bits", async () => {
  const { STARTS, judgeNetplay, buildNetAutomapWad } = await import("../scenarios/netlineautomap.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetAutomapWad().length > 0);
  const good = LINES.map((l) => ({ flags: l.flags, automapStyle: l.style, mapped: l.mapped }));
  const member = (role) => ({ role, c: { role } });
  let stopped = false;
  const deps = (rowsFor, hums) => ({
    exec: async (c, t) => { if (t === "puke 2") stopped = true; return t === "listsoundchannels" ? (hums(c, stopped) ? `${HUM} at (0, 0, 0)` : "") : ""; },
    waitTics: async () => {}, join: async () => member("latejoin"), lines: async (c) => rowsFor(c),
  });
  const set = { server: member("server"), clients: [member("player")] };
  const ok = await judgeNetplay(set, "MAP01 lan", {}, deps(() => good, (c, s) => !s));
  assert.equal(ok.failed, 0, ok.line);
  stopped = false;
  const deaf = await judgeNetplay(set, "MAP01 lan", {}, deps(() => good, () => false));
  assert.match(deaf.line, /never hummed/);
  stopped = false;
  const loud = await judgeNetplay(set, "MAP01 lan", {}, deps(() => good, () => true));
  assert.match(loud.line, /left the polyobject humming/);
  stopped = false;
  const joinerMapped = good.map((r, k) => (k === 0 ? { ...r, mapped: 0 } : r));
  const joiner = await judgeNetplay(set, "MAP01 lan", {}, deps((c) => (c.role === "latejoin" ? joinerMapped : good), (c, s) => !s));
  assert.equal(joiner.failed, 0, joiner.line);
});
