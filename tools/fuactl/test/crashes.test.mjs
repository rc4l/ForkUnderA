import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { crashHeadline, quitFailed, quitOutcome, recentCrashes, summarizeCrash } from "../src/crashes.mjs";

const CRASH = `=== MCP ENGINE CRASH ===
code: 0xc0000005
fault_addr: 00007FF7C5946912
pid: 31504

backtrace:
fault stack:
  #0 FConsoleBuffer::AddText + 0x32  c_consolebuffer.cpp:102
  #1 AddToConsole + 0x171  c_console.cpp:766
  #2 PrintString + 0x2fb  c_console.cpp:908`;

const ABORT = `=== MCP ENGINE ABORT ===
reason: vectored: exception 0xc0000005 at 00007FFBB619DABF
pid: 47724

backtrace:
  #0 WriteAbortReport + 0x94  [0x00007FF666E97534]
  #1 MCP_VectoredFilter + 0x7c  [0x00007FF666E9742C]`;

test("a crash file's gist is its code and the top of its fault stack", () => {
  assert.deepEqual(summarizeCrash(CRASH, 2), { why: "code: 0xc0000005", seams: "", stack: ["#0 FConsoleBuffer::AddText + 0x32  c_consolebuffer.cpp:102", "#1 AddToConsole + 0x171  c_console.cpp:766"] });
});

test("an abort is summed up by its reason and its backtrace", () => {
  assert.deepEqual(summarizeCrash(ABORT), { why: "reason: vectored: exception 0xc0000005 at 00007FFBB619DABF", seams: "", stack: ["#0 WriteAbortReport + 0x94  [0x00007FF666E97534]", "#1 MCP_VectoredFilter + 0x7c  [0x00007FF666E9742C]"] });
  assert.deepEqual(summarizeCrash("nothing"), { why: "", seams: "", stack: [] });
});

// [Doruk-Aksoy] A netshaders client stalled 30 s opening a catalogue file under load, and the suite called it a crash with no stack.
const HANG = `=== MCP ENGINE HANG ===
reason: main loop stalled for 30s
pid: 29400
seams: main none, game none

stuck thread backtrace:
  #0 ZwCreateFile + 0x14  [0x7ffb19fee094]
  #1 CreateFileW + 0x5f9  [0x7ffb1786ea39]`;

test("a hang file is named a hang, with its reason and the stuck thread's frames", () => {
  assert.deepEqual(summarizeCrash(HANG), { why: "reason: main loop stalled for 30s", seams: "main none, game none", stack: ["#0 ZwCreateFile + 0x14  [0x7ffb19fee094]", "#1 CreateFileW + 0x5f9  [0x7ffb1786ea39]"] });
  assert.equal(crashHeadline("/l/e.log.crash", HANG), "engine hung -- /l/e.log.crash");
  assert.equal(crashHeadline("/l/e.log.crash", CRASH), "engine crashed -- /l/e.log.crash");
  assert.equal(crashHeadline("/l/e.log.crash", ABORT), "engine crashed -- /l/e.log.crash");
});

// [rc4l] The mac file: a signal line and backtrace_symbols frames with no '#', which used to sum up as no stack at all.
const MAC = `=== MCP ENGINE CRASH ===
signal: 11 SIGSEGV (segmentation fault)
fault_addr: 0x348
pid: 3311
seams: main none, game none

backtrace:
0   forkundera                          0x000000010351e1c4 _ZN12_GLOBAL__N_112CrashHandlerEiP9__siginfoPv + 296
1   libsystem_platform.dylib            0x000000018a699744 _sigtramp + 56
2   forkundera                          0x000000010351e410 _Z16Cmd_dumprendererR12FCommandLineP11APlayerPawni + 280`;

test("a macOS crash is summed up by its signal and its backtrace_symbols frames", () => {
  const s = summarizeCrash(MAC, 3);
  assert.equal(s.why, "signal: 11 SIGSEGV (segmentation fault)");
  assert.equal(s.seams, "main none, game none");
  assert.equal(s.stack.length, 3);
  assert.match(s.stack[2], /^2 +forkundera +0x000000010351e410 _Z16Cmd_dumprenderer/);
});

test("a crash names the seam each thread was in", () => {
  const text = CRASH.replace("pid: 31504\n", "pid: 31504\nseams: main copy/fill, game none\n");
  assert.equal(summarizeCrash(text).seams, "main copy/fill, game none");
});

test("recent crash files are found in fuactl's folders, newest first, and older ones left out", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "crashes-"));
  for (const [sub, name, ageMs] of [["fuactl-a", "engine-7799.log.crash", 1000], ["fuactl-b", "engine-7801.log.crash", 0], ["fuactl-c", "engine-7796.log.crash", 10 * 3600 * 1000], ["other", "x.crash", 0]]) {
    fs.mkdirSync(path.join(dir, sub), { recursive: true });
    const file = path.join(dir, sub, name);
    fs.writeFileSync(file, CRASH);
    const at = (Date.now() - ageMs) / 1000;
    fs.utimesSync(file, at, at);
  }
  fs.writeFileSync(path.join(dir, "fuactl-file"), "not a folder");
  const found = recentCrashes(Date.now() - 3600 * 1000, dir).map((c) => path.basename(path.dirname(c.file)));
  assert.deepEqual(found, ["fuactl-b", "fuactl-a"]);
});

test("a quit that left its own crash file did not stop cleanly, however the port closed", () => {
  const crash = { file: "/tmp/fuactl-1/engine-7799.log.crash", at: 1 };
  assert.equal(quitOutcome("stopped", [], 7799), "stopped");
  assert.equal(quitOutcome("stopped", [crash], 7799), "crashed quitting (/tmp/fuactl-1/engine-7799.log.crash)");
  assert.equal(quitOutcome("refused", [crash], 7799), "refused");
  assert.equal(quitOutcome("absent", [crash], 7799), "absent");
});

test("another instance's crash says nothing of the one that quit", () => {
  const other = { file: "/tmp/fuactl-1/engine-7796.log.crash", at: 1 };
  assert.equal(quitOutcome("stopped", [other], 7799), "stopped");
  assert.equal(quitOutcome("stopped", [other, { file: "/tmp/fuactl-2/engine-7799.log.crash", at: 2 }], 7799), "crashed quitting (/tmp/fuactl-2/engine-7799.log.crash)");
});

test("a quit fails when it was refused, timed out or crashed", () => {
  for (const outcome of ["running", "refused", "crashed quitting (x)"]) assert.equal(quitFailed(outcome), true);
  for (const outcome of ["stopped", "absent", "stopped orphan pid 12"]) assert.equal(quitFailed(outcome), false);
});
