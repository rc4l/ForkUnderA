// [Kaori-Chani] netsplitskip's reads and judge: the ghostframe line's nothing-new counts and
// ghostMS a tic, the refresh line's held pumps, and the verdict over the alternating phases.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readPasses, readHeld, judgeSplit, buildSplitWad, PHASES }
  from "../scenarios/netsplitskip.mjs";

// [Kaori-Chani] The line as perf 4 prints it, a skipping phase's figures unless given.
const line = (o = {}) => {
  const { ms = "0.24", tics = "0.50", runs = "2.00" } = o;
  const { nothingNew = 35, skipped = 35, fills = 140 } = o;
  return "[snap] ghostframe: 98 mirrors | near 98 (max 98) mid 0 far 0 | relink 0 (max 0, "
    + "0.000 ms/f) linked 98 box floors 0.00 create 0.0 (recreate 0.0) | gc 12-13MB | "
    + `ghostMS 9.9 (${ms}/f) | sim 9 ms/s display 31 ms/s | tics ${tics}/f runs ${runs}/tic `
    + `(${nothingNew} nothing new, ${skipped} skipped) | think 0.00/f fx 0.00/f parse 0.00/f `
    + `gtick 0.00/f netupd 0.00/f | ${fills} fills/5s`;
};
const RUN = line({ ms: "0.20", tics: "0.40", runs: "2.50", skipped: 0, fills: 175 });
const SKIP = line();
// [Kaori-Chani] The server's refresh line, holdback's own count before chunkdelay's.
const REFRESH = "[snap] refresh: 35.0 Hz per contested entity (6 contested, 0.2 rec/frame, "
  + "100% fresh) | resend 0.0 rec/f (0 B/f) | inject ackdelay 0, loss 0% (0 dropped), "
  + "holdback 0% (0 held), deathloss 0 (0 dropped), chunkdelay 10 ms (70 held, 0 at the next "
  + "pump)";
// [Kaori-Chani] The line as the parent printed it, with no nothing-new counts.
const PARENT = "[snap] ghostframe: 98 mirrors | ghostMS 9.9 (0.20/f) | sim 9 ms/s display "
  + "31 ms/s | tics 0.40/f runs 2.50/tic | think 0.00/f fx 0.00/f parse 0.00/f gtick 0.00/f "
  + "netupd 0.00/f | 175 fills/5s";

const phase = (noskip, text) => ({ noskip, passes: readPasses(text), held: readHeld(REFRESH) });

test("the newest line's counts and ghostMS a tic are read; the parent's line has none", () => {
  const p = readPasses(`${SKIP}\n${RUN}\n`);
  assert.deepEqual({ ...p, msPerTic: Number(p.msPerTic.toFixed(3)) },
    { msPerTic: 0.5, runs: 2.5, nothingNew: 35, skipped: 0, fills: 175 });
  assert.equal(readPasses(`${RUN}\n${SKIP}\n`).skipped, 35);
  assert.equal(readPasses(PARENT), null);
});

test("the newest refresh line's delay and held pumps are read", () => {
  assert.deepEqual(readHeld(`${REFRESH}\n`), { delay: 10, held: 70, late: 0 });
  assert.equal(readHeld(""), null);
});

test("passes run with the skip off and skipped with it on, ghostMS a tic lower, pass", () => {
  const r = judgeSplit("x", PHASES.map((n) => phase(n, n ? RUN : SKIP)));
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /0\.500 running .*\(20% of the runs\) and 0\.480 skipping/);
});

test("passes skipped with the skip off, or some run with it on, fail naming the phase", () => {
  const r = judgeSplit("x", [phase(1, SKIP), phase(0, SKIP)]);
  assert.match(r.line, /phase 1 \(fua_csnap_noskip 1\): 35 of 35 passes with nothing new skipped/);
  const half = line({ runs: "2.20", skipped: 20, fills: 154 });
  assert.match(judgeSplit("x", [phase(1, RUN), phase(0, half)]).line,
    /20 of 35 .* skipped, not all/);
});

test("ghostMS a tic no lower when skipping fails", () => {
  const slow = line({ ms: "0.30" });
  assert.match(judgeSplit("x", [phase(1, RUN), phase(0, slow)]).line,
    /0\.600 skipping, not below 0\.500/);
});

test("no split, no nothing-new pass, or the parent's line fails, saying which", () => {
  const held0 = { noskip: 0, passes: readPasses(SKIP), held: { delay: 10, held: 0, late: 0 } };
  assert.match(judgeSplit("x", [phase(1, RUN), held0]).line, /held no chunks/);
  const none = line({ ms: "0.20", nothingNew: 0, skipped: 0 });
  assert.match(judgeSplit("x", [phase(1, none), phase(0, SKIP)]).line, /no pass with nothing new/);
  assert.match(judgeSplit("x", [phase(1, PARENT), phase(0, PARENT)]).line, /no ghostframe line/);
});

test("the map carries its every-tic script", () => {
  const bytes = buildSplitWad();
  assert.ok(bytes.includes(Buffer.from("BEHAVIOR", "latin1")));
  assert.ok(bytes.includes(Buffer.from("split\0", "latin1")));
});
