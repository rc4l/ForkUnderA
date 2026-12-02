import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { buildMap, buildPk3, judgeFlags, runInUzdoom, CASES, TEST_LINE, RESERVED, BLOCK_PLAYERS_DOOM, BLOCK_PLAYERS } from "../scenarios/mbfcompat.mjs";

test("the test line is the east wall with the reserved bit and block-players", () => {
  const m = buildMap();
  assert.ok(TEST_LINE >= 0);
  assert.equal(m.lines[TEST_LINE].doomflags, RESERVED | BLOCK_PLAYERS_DOOM);
  assert.equal(m.lines.filter((l) => l.doomflags).length, 1);
});

test("each case's pk3 holds its COMPLVL, its MAP01 definition and, for UZDoom, the probe", () => {
  const text = (c, o) => buildPk3(c, o).toString("latin1");
  const [plain, , complvl, basemap] = CASES;
  assert.ok(!text(plain).includes("complvl.txt") && !text(plain).includes("mapinfo.txt"));
  assert.ok(text(complvl).includes("complvl.txt") && text(complvl).includes("mapinfo.txt"));
  assert.ok(text(basemap).includes("complvl.txt") && !text(basemap).includes("mapinfo.txt"));
  assert.ok(text(plain, { probe: true }).includes("zscript.txt") && text(plain, { probe: true }).includes("mapinfo.txt"));
});

test("a case passes when block-players is kept or dropped as UZDoom has it", () => {
  const kept = CASES[0], dropped = CASES[1];
  assert.equal(judgeFlags(kept, BLOCK_PLAYERS | 1), null);
  assert.equal(judgeFlags(dropped, 1), null);
  assert.equal(judgeFlags(kept, 1), "plain: block-players dropped, UZDoom keeps it");
  assert.equal(judgeFlags(dropped, BLOCK_PLAYERS), "compatmode8: block-players kept, UZDoom drops it");
  assert.equal(judgeFlags(kept, null), "plain: the test line's flags were never read");
});

test("UZDoom runs every case with its compatmode and is judged by the probe's line", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "mbfcompat-test-"));
  const asked = [];
  const pass = runInUzdoom({ dir, run: (o) => { asked.push(o); return `zxline ${BLOCK_PLAYERS}\nzxline ${CASES[asked.length - 1].kept ? BLOCK_PLAYERS : 0}`; } });
  assert.equal(pass.failed, 0, pass.line);
  assert.equal(asked.length, CASES.length);
  assert.match(asked[1].chain, /compatmode 8;wait 2;map MAP01;/);
  assert.equal(asked[0].chain, "wait 5;quit");
  const fail = runInUzdoom({ dir, run: () => "" });
  assert.equal(fail.failed, 1);
  assert.match(fail.line, /^FAIL uzdoom: plain: the test line's flags were never read/);
  fs.rmSync(dir, { recursive: true, force: true });
});
