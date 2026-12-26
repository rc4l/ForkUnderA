import { test } from "node:test";
import assert from "node:assert/strict";
import { failingLines, parseExpectFail, classifyOutcome, staleEntries } from "../src/expectfail.mjs";

const LIST = `# level 3: legacy mirrors not sent yet
netsync   FAIL MAP01 client 1:   actor 12
netsync FAIL MAP01 late joiner

acsfields error: rpc timeout
`;

test("expectfail: the list's entries, comments and blank lines skipped, whitespace squashed", () => {
  assert.deepEqual(parseExpectFail(LIST), [
    { scenario: "netsync", prefix: "FAIL MAP01 client 1: actor 12", line: 2 },
    { scenario: "netsync", prefix: "FAIL MAP01 late joiner", line: 3 },
    { scenario: "acsfields", prefix: "error: rpc timeout", line: 5 },
  ]);
  assert.deepEqual(parseExpectFail(""), []);
});

test("expectfail: a line naming no failing line is refused with its number", () => {
  assert.throws(() => parseExpectFail("netsync"), /line 1: "netsync" wants a scenario then the start of its FAIL line/);
  assert.throws(() => parseExpectFail("# ok\nnetsync PASS MAP01"), /line 2:/);
});

test("expectfail: failing lines are the FAIL lines and a thrown scenario's error", () => {
  const out = { lines: ["PASS MAP01 a", "FAIL MAP01 b", "note", "error: boom", "a FAIL inside"], code: 1 };
  assert.deepEqual(failingLines(out), ["FAIL MAP01 b", "error: boom"]);
  assert.deepEqual(failingLines({ code: 1 }), []);
});

test("expectfail: a scenario failing only its listed lines is expected, padding and values after the prefix aside", () => {
  const entries = parseExpectFail(LIST);
  const out = { lines: ["PASS MAP01 server", "FAIL MAP01 client 1:  actor 12 at 31.5 units", "FAIL MAP01 late joiner missed 3"], code: 1 };
  const r = classifyOutcome("netsync", out, entries);
  assert.equal(r.kind, "expected");
  assert.deepEqual([...r.matched].map((e) => e.line), [2, 3]);
});

test("expectfail: a failing line no entry starts, or another scenario's entry, is unexpected", () => {
  const entries = parseExpectFail(LIST);
  const r = classifyOutcome("netsync", { lines: ["FAIL MAP01 late joiner", "FAIL MAP01 client 2: actor 9"], code: 1 }, entries);
  assert.equal(r.kind, "unexpected");
  assert.deepEqual([...r.matched].map((e) => e.line), [3]);
  assert.equal(classifyOutcome("acsfields", { lines: ["FAIL MAP01 late joiner"], code: 1 }, entries).kind, "unexpected");
});

test("expectfail: a failure with no failing line to match is unexpected, and a pass matches nothing", () => {
  const entries = parseExpectFail(LIST);
  assert.equal(classifyOutcome("netsync", { lines: ["the engine stalled"], code: 1 }, entries).kind, "unexpected");
  const pass = classifyOutcome("netsync", { lines: ["PASS MAP01"], code: 0 }, entries);
  assert.equal(pass.kind, "pass");
  assert.equal(pass.matched.size, 0);
});

test("expectfail: stale entries are those whose scenario ran and matched nothing", () => {
  const entries = parseExpectFail(LIST);
  assert.deepEqual(staleEntries(entries, new Set(["netsync"]), new Set([entries[0]])).map((e) => e.line), [3]);
  assert.deepEqual(staleEntries(entries, new Set(), new Set()), []);
});

test("expectfail: the repo's gate list parses and names only scenarios that exist", async () => {
  const fs = await import("node:fs");
  const url = await import("node:url");
  const root = url.fileURLToPath(new URL("..", import.meta.url));
  const entries = parseExpectFail(fs.readFileSync(`${root}expect-fail.txt`, "utf8"));
  assert.ok(entries.length > 0);
  for (const e of entries) assert.ok(fs.existsSync(`${root}scenarios/${e.scenario}.mjs`), `${e.scenario} (line ${e.line}) has no scenario`);
});
