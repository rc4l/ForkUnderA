// [Doruk-Aksoy] The crandom scenario: its DECORATE, the map placing it, and each judge's reading of a log, a dump and a world.
import { test } from "node:test";
import assert from "node:assert/strict";
import zlib from "node:zlib";
import { buildDecorate, buildMap, roundStates, judgeRangeLog, seqBlocks, judgeSeq, streamOf, judgeStreams, netFaults, uzdoomChain, runInUzdoom,
  NUM, ISO, CTL, SEQ, SEED, SEQ_DRAWS, UNTOUCHED } from "../scenarios/decoraterandom.mjs";

test("the map places the range, client-side and sequence actors the DECORATE defines", () => {
  const decorate = buildDecorate();
  const map = buildMap();
  for (const [cls, num] of [["ZxRandRange", NUM.range], ["ZxRandCs", NUM.cs], ["ZxRandSeq", NUM.seq]]) {
    assert.match(decorate, new RegExp(`actor ${cls} ${num}\\n`));
    assert.ok(map.things.some((t) => t.type === num), cls);
  }
  assert.match(decorate, /actor ZxRandCs \d+\n\{\n\t\+CLIENTSIDE/);
});

test("every round draws each of the family, named and not, and only ours gets the float pick and the constant", () => {
  const ours = roundStates().join("\n"), shared = roundStates({ withFua: false }).join("\n");
  for (const call of ["crandom(", `CRandom[${ISO}](`, "cfrandom(", `cfrandom[${ISO}](`, "crandom2(", `crandom2[${ISO}](`, "crandompick(", `crandompick[${ISO}](`, "cfrandompick("]) {
    assert.ok(shared.includes(call), call);
  }
  assert.ok(ours.includes("cfrandompick(0.25, 0.5)") && !shared.includes("cfrandompick(0.25, 0.5)"));
  assert.ok(buildDecorate().startsWith("const int crandom = 3;") && !buildDecorate({ withFua: false }).includes("const int crandom"));
  // [Doruk-Aksoy] ISO's playsim twin exists only by being named, and only the world actor draws CTL.
  assert.match(buildDecorate(), new RegExp(`random\\[${ISO}\\]\\(0, 1\\)`));
  assert.equal((buildDecorate().match(new RegExp(`random\\[${CTL}\\]`, "g")) || []).length, 2);
});

test("a range log passes only with each id's passes and no fail", () => {
  const log = "zxrand range pass\nzxrand cs pass\n";
  assert.deepEqual(judgeRangeLog(log), []);
  assert.equal(judgeRangeLog("zxrand range pass\n").length, 1);
  assert.equal(judgeRangeLog(log + "zxrand cs fail\n").length, 1);
  assert.deepEqual(judgeRangeLog(log + log, { times: 2 }), []);
  assert.equal(judgeRangeLog(log, { ids: ["range"], times: 2 }).length, 1);
});

test("the seed judge wants the last two sequences equal, in range and not one value", () => {
  const block = (vals) => `zxseq begin\r\n${vals.join("\r\n")}\r\nzxseq end\r\n`;
  const log = block([5, 6, 7]) + block([1, 2, 3]) + "\x1cGnoise\n" + block([1, 2, 3]);
  assert.deepEqual(seqBlocks(log), [[5, 6, 7], [1, 2, 3], [1, 2, 3]]);
  assert.deepEqual(judgeSeq(seqBlocks(log)), []);
  assert.equal(judgeSeq([[1, 2, 3]]).length, 1);
  assert.match(judgeSeq([[1, 2, 3], [1, 2, 4]]).join(), /same seed gave/);
  assert.match(judgeSeq([[1, 2], [1, 2]]).join(), /a sequence logged/);
  assert.match(judgeSeq([[4, 4, 4], [4, 4, 4]]).join(), /one value/);
  assert.match(judgeSeq([[1, 2, 2000000], [1, 2, 2000000]]).join(), /a sequence logged/);
  assert.equal(SEQ_DRAWS, 3);
});

test("the stream judge finds streams by zlib's CRC and wants ISO as seeded and CTL moved", () => {
  const dump = (iso, ctl) => ({ rngs: [{ c: zlib.crc32(ISO), ...iso }, { c: zlib.crc32(CTL), ...ctl }] });
  const seeded = { i: UNTOUCHED, u: 11 };
  assert.deepEqual(streamOf(dump(seeded, seeded), ISO), { c: zlib.crc32(ISO), ...seeded });
  assert.deepEqual(judgeStreams(dump(seeded, { i: 3, u: 1 }), dump(seeded, { i: 4, u: 1 })), []);
  // [Doruk-Aksoy] Twenty draws bring the index back to UNTOUCHED, so a changed state word alone must count as a move.
  assert.equal(judgeStreams(dump(seeded, { i: 3, u: 1 }), dump({ i: UNTOUCHED, u: 12 }, { i: 4, u: 1 })).length, 1);
  assert.equal(judgeStreams(dump({ i: 5, u: 11 }, { i: 3, u: 1 }), dump({ i: 5, u: 11 }, { i: 4, u: 1 })).length, 1);
  assert.match(judgeStreams(dump(seeded, { i: 3, u: 1 }), dump(seeded, { i: 3, u: 1 })).join(), /never moved/);
  assert.deepEqual(judgeStreams(dump(seeded, { i: 3, u: 1 }), dump(seeded, { i: 3, u: 1 }), { playsimDrew: false }), []);
  assert.match(judgeStreams({ rngs: [] }, { rngs: [] }, { playsimDrew: false }).join(), /no playsim stream/);
});

test("the net judge wants the range pass everywhere and the client-side pass on clients only", () => {
  const rows = (...c) => c.map((x) => ({ c: x }));
  assert.deepEqual(netFaults("s", rows("ZxRandPass"), { server: true }), []);
  assert.equal(netFaults("s", rows("ZxRandPass", "ZxRandCsPass"), { server: true }).length, 1);
  assert.deepEqual(netFaults("c", rows("ZxRandPass", "ZxRandCsPass"), { server: false }), []);
  assert.equal(netFaults("c", rows("ZxRandPass"), { server: false }).length, 1);
  assert.equal(netFaults("c", rows("ZxRandPass", "ZxRandCsPass", "ZxRandCsFail"), { server: false }).length, 1);
  assert.equal(netFaults("c", rows("ZxRandFail", "ZxRandCsPass"), { server: false }).length, 1);
});

test("UZDoom seeds twice with our syntax and is judged on the shared checks", () => {
  assert.equal((uzdoomChain().match(new RegExp(`rngseed set ${SEED};map MAP01`, "g")) || []).length, 2);
  let pk3 = null;
  const log = "zxrand range pass\nzxrand cs pass\n" + ["", ""].map(() => `zxseq begin\n1\n2\n3\nzxseq end\n`).join("");
  const r = runInUzdoom({ run: (opts) => { pk3 = opts.pk3; return log; } });
  assert.equal(r.failed, 0, r.line);
  assert.ok(pk3.endsWith("decoraterandom-uz.pk3"));
  assert.match(runInUzdoom({ run: () => "" }).line, /^FAIL uzdoom/);
});

test("the crandom sequence actor draws on SEQ", () => {
  assert.equal((buildDecorate().match(new RegExp(`crandom\\[${SEQ}\\]`, "g")) || []).length, SEQ_DRAWS);
});
