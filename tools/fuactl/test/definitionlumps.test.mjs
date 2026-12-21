import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad, wad } from "../src/udmf.mjs";
import { buildSprofsWad, ROOMS, BOXES, VANTAGES } from "../scenarios/sprofs.mjs";
import { buildDefcvarsIwad, buildDefcvarsPwad, cvarValue, judgeDefcvars, WANT, LOG_LINES, IWAD_CURRENT, IWAD_OLD } from "../scenarios/defcvars.mjs";

test("the SPROFS wad carries the lump, its sprites between markers, and a vantage and box per room", () => {
  const names = readWad(buildSprofsWad()).map((l) => l.name);
  assert.equal(names[0], "SPROFS");
  assert.deepEqual(names.slice(1, 6), ["S_START", "COLUA0", "PLAYA1", "SARGA1", "S_END"]);
  assert.equal(VANTAGES.length, ROOMS.length);
  assert.deepEqual(Object.keys(BOXES.MAP01), ROOMS.map(([name]) => name));
});

test("the DEFCVARS IWAD is the base with both lumps added and an IWAD header", () => {
  const base = wad([{ name: "FREEDOOM", data: "x" }]);
  const out = buildDefcvarsIwad(base);
  assert.equal(out.toString("latin1", 0, 4), "IWAD");
  const lumps = readWad(out);
  assert.deepEqual(lumps.map((l) => l.name), ["FREEDOOM", "DEFCVARS", "DEFCVARS"]);
  assert.equal(lumps[1].data.toString("latin1"), IWAD_CURRENT);
  assert.equal(lumps[2].data.toString("latin1"), IWAD_OLD);
  assert.equal(readWad(buildDefcvarsPwad())[0].name, "DEFCVARS");
});

test("a console answer gives the cvar's value, its case ignored", () => {
  assert.equal(cvarValue('"Gamma" is "1.25"', "gamma"), "1.25");
  assert.equal(cvarValue("Unknown console command 'r_spriteadjust'", "r_spriteadjust"), null);
});

test("the judge passes the wanted values and log, and names each miss", () => {
  const log = LOG_LINES.join("\n");
  assert.equal(judgeDefcvars("MAP01 vk", WANT, log).failed, 0);
  const wrong = judgeDefcvars("MAP01 vk", { ...WANT, crosshair: "0", r_spriteadjust: null }, LOG_LINES.slice(1).join("\n"));
  assert.equal(wrong.failed, 1);
  assert.match(wrong.line, /crosshair is 0, not 2/);
  assert.match(wrong.line, /r_spriteadjust is missing, not 0/);
  assert.match(wrong.line, /lacks "Cannot load DEFCVARS from a wadfile!"/);
});
