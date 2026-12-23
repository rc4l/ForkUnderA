import { test } from "node:test";
import assert from "node:assert/strict";
import {
  alphaOf, judgeTrack, groupRecords, censusAnswered, judgeNetplay, CONFIGS, SCRIPTS, PULSE_CLASS,
  STEALTH_CLASS,
  HITS, PULSE_RENDER_MAX, STEALTH_RENDER_MAX, LAG_READS,
} from "../scenarios/netfadepulse.mjs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("script 1 hurts the stealth actor, TID 2, by one point", () => {
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, 2, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 0,
    PCD.LSPEC1 + 2, SPECIAL.Thing_Damage, PCD.TERMINATE]);
});

// [Kaori-Chani] A snapshot client is read through its mirror, and each class apart.
test("each class's alpha is read from its mirror under the snapshot", () => {
  const rows = [{ c: PULSE_CLASS, alpha: 0.5 }, { c: PULSE_CLASS, alpha: 0.25, mirror: 1 },
    { c: STEALTH_CLASS, alpha: 0.75 }];
  assert.equal(alphaOf(rows, PULSE_CLASS), 0.5);
  assert.equal(alphaOf(rows, PULSE_CLASS, true), 0.25);
  assert.equal(alphaOf(rows, STEALTH_CLASS), 0.75);
  assert.equal(alphaOf(rows, STEALTH_CLASS, true), null);
  assert.equal(alphaOf([{ c: PULSE_CLASS }], PULSE_CLASS), 1, "a row without an alpha is opaque");
  assert.equal(alphaOf(null, PULSE_CLASS), null);
});

// [Kaori-Chani] The pulse's triangle, 1/32 a tic between a quarter and opaque.
const pulse = Array.from({ length: 60 }, (_, i) => {
  const p = i % 48;
  return p < 24 ? 1 - p / 32 : 0.25 + (p - 24) / 32;
});

test("a client on the server's reads, between them, or up to three reads behind keeps to them",
  () => {
    assert.deepEqual(judgeTrack(pulse, pulse), []);
    const behind = [...pulse.slice(0, LAG_READS), ...pulse.slice(0, -LAG_READS)];
    assert.deepEqual(judgeTrack(pulse, behind), []);
    // [Kaori-Chani] In 63rds, as an old render word drew it.
    assert.deepEqual(judgeTrack(pulse, pulse.map((a) => Math.round(a * 63) / 63)), []);
    // [Kaori-Chani] A bounce between two reads, the client drawing it.
    assert.deepEqual(judgeTrack([0.375, 0.3125, 0.3125, 0.375], [0.375, 0.3125, 0.25, 0.3125]),
      []);
    // [Kaori-Chani] Reads two tics apart, the client drawing the tic between them.
    const evens = pulse.filter((_, i) => i % 2 === 0), odds = pulse.filter((_, i) => i % 2 === 1);
    assert.deepEqual(judgeTrack(evens, odds.slice(0, evens.length - 1)), []);
    assert.deepEqual(judgeTrack([0, 0, 1], [0, 1, 1]), [],
      "a hit read by the client a moment before the server's read");
  });

// [Doruk-Aksoy] A client two reads behind at the first read, which only history before it can judge.
test("reads before from are history, so a client behind at the first judged read keeps to them", () => {
  const late = pulse.slice(0, -2);
  assert.match(judgeTrack(pulse.slice(2), late)[0], /^read 0: alpha 1\.0000/, "no history");
  const history = [null, null, null, ...pulse.slice(1, -2)];
  assert.deepEqual(judgeTrack(pulse, history, { from: LAG_READS }), []);
  assert.deepEqual(judgeTrack(pulse, history, { from: LAG_READS - 1 })[0], "read 2: no mirror");
});

test("a client six reads behind, frozen, or with no mirror is off the server's", () => {
  const far = [...pulse.slice(0, 6), ...pulse.slice(0, -6)];
  assert.ok(judgeTrack(pulse, far).length > 0);
  const frozen = pulse.map(() => pulse[0]);
  assert.match(judgeTrack(pulse, frozen)[0],
    /^read 5: alpha 1\.0000, server 0\.9375\/0\.9063\/0\.8750\/0\.8438\/0\.8125$/);
  assert.deepEqual(judgeTrack([0.5, null], [null, 0.5]), ["read 0: no mirror"]);
  assert.deepEqual(judgeTrack([null], [0.5]), ["read 0: alpha 0.5000, server none"]);
});

test("a group's records are read off a class's own census line", () => {
  const text = [
    `  ${PULSE_CLASS}X               9 dirty records, 36 B, render 9 (36 B)`,
    `  ${PULSE_CLASS}                140 dirty records, 560 B, render 140 (560 B), fade 2 (18 B)`,
    `  ${STEALTH_CLASS}               3 dirty records, 12 B, appear 3 (6 B)`,
    "fua_snap_dirtyclasses: 3 classes listed, over this report window",
  ].join("\r\n");
  assert.equal(groupRecords(text, PULSE_CLASS), 140);
  assert.equal(groupRecords(text, PULSE_CLASS, "fade"), 2);
  assert.equal(groupRecords(text, STEALTH_CLASS), 0, "a line with no render group");
  assert.equal(groupRecords(text, "Other"), 0);
  assert.equal(groupRecords(undefined, PULSE_CLASS), 0);
  assert.ok(censusAnswered(text));
  assert.ok(!censusAnswered("fua_snap_dirtyclasses: 0 classes listed, over this report window"));
  assert.ok(!censusAnswered("fua_snap_dirtyclasses has tallied nothing: it is off."));
  assert.ok(!censusAnswered(undefined));
});

// [Kaori-Chani] A server bridge whose tic moves 5 a read, and whose census lists `counts` in turn.
function server(counts) {
  const listeners = [];
  let tic = 0, census = 0;
  return {
    asked: [],
    onEvent: (fn) => {
      listeners.push(fn);
      return () => listeners.splice(listeners.indexOf(fn), 1);
    },
    rpc: async function (cmd, args) {
      if (cmd === "sim.tic") return { gametic: (tic += 5) };
      if (cmd === "console.exec") {
        this.asked.push(args.text);
        if (args.text.startsWith("fua_snap_dirtyclasses")) {
          const [p, s] = counts[census++];
          const text = `  ${PULSE_CLASS} ${p} dirty records, 0 B, render ${p} (0 B)\n`
            + `  ${STEALTH_CLASS} ${s} dirty records, 0 B, render ${s} (0 B)\n`
            + "fua_snap_dirtyclasses: 2 classes listed, over this report window\n";
          setTimeout(() => listeners.forEach((fn) => fn("out", { text })), 5);
        }
      }
      return {};
    },
  };
}

test("a level 3 set judges each client's two tracks and the server's two censuses", async () => {
  const sc = server([[10, 5], [10 + PULSE_RENDER_MAX, 5 + STEALTH_RENDER_MAX + 1]]);
  const step = new Map();
  const rows = async (c, extra = {}) => {
    const i = step.get(c) ?? 0;
    step.set(c, i + 1);
    const a = c.dark ? 1 : pulse[i % pulse.length];
    const mine = extra.mirrors === 1 ? { mirror: 1 } : {};
    return [{ c: PULSE_CLASS, alpha: a, ...mine }, { c: STEALTH_CLASS, alpha: a, ...mine }];
  };
  const set = {
    server: { c: sc },
    clients: [{ role: "player", player: 0, c: {} },
      { role: "observer", player: 1, c: { dark: true } }],
  };
  const { lines, failed } = await judgeNetplay(set, "MAP01", {}, { rows });
  const reads = HITS * 6;
  assert.equal(sc.asked.filter((t) => t === "puke 1").length, HITS);
  assert.equal(step.get(sc), reads + LAG_READS, "history, then six batches a hit, a tic read before each");
  assert.equal(failed, 3);
  const kept = `its mirror's alpha kept to the server's over ${reads} reads`;
  assert.equal(lines[0], `PASS MAP01 player player 0 ${PULSE_CLASS}: ${kept}`);
  assert.equal(lines[1], `PASS MAP01 player player 0 ${STEALTH_CLASS}: ${kept}`);
  assert.match(lines[2], new RegExp(`^FAIL MAP01 observer player 1 ${PULSE_CLASS}: \\d+ of `
    + `${reads} reads off the server's: read \\d+: alpha 1\\.0000`));
  assert.match(lines[3], new RegExp(`^FAIL MAP01 observer player 1 ${STEALTH_CLASS}: `));
  assert.equal(lines[4], `PASS MAP01 server ${PULSE_CLASS}: ${PULSE_RENDER_MAX} render records `
    + `(0 fade) over ${HITS} hits, at most ${PULSE_RENDER_MAX}`);
  assert.equal(lines[5], `FAIL MAP01 server ${STEALTH_CLASS}: ${STEALTH_RENDER_MAX + 1} render `
    + `records (0 fade) over ${HITS} hits, more than ${STEALTH_RENDER_MAX}, as when the alpha `
    + "alone sends one every tic");
});

test("the configs are the snapshot netcode at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap,
    c.serverCvars.fua_snap_nolegacy]), [["snap", 1, 2], ["snap3", 1, 3]]);
});
