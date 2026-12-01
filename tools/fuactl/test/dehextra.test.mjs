import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const STATIC = fileURLToPath(new URL("../../../src/zandronum/wadsrc/static/", import.meta.url));

// [rc4l] DEHSUPP's InfoNames list, where Thing N is entry N-1.
function infoNames() {
  const text = fs.readFileSync(path.join(STATIC, "dehsupp.txt"), "latin1").replace(/\/\/[^\n]*/g, "");
  const block = text.match(/\bInfoNames\s*\{([^}]*)\}/)[1];
  return block.split(",").map((s) => s.trim()).filter(Boolean);
}

// [rc4l] The Deh_Actor_N classes dehextra.txt defines.
function dehActorClasses() {
  const text = fs.readFileSync(path.join(STATIC, "actors/shared/dehextra.txt"), "latin1");
  return [...text.matchAll(/^\s*actor\s+(Deh_Actor_\d+)\b/gim)].map((m) => m[1]);
}

test("Thing 145 is the music changer, as in UZDoom and dsda-doom", () => {
  assert.equal(infoNames()[144], "MusicChanger");
});

test("Thing N past 145 is Deh_Actor_<N-1>, the name GZDoom-era DECORATE replaces", () => {
  const names = infoNames();
  // [rc4l] Eviternity II's `FormerCorporal replaces Deh_Actor_150` means its "Thing 151 (_Former Corporal)".
  assert.equal(names[151 - 1], "Deh_Actor_150");
  for (let thing = 146; thing <= names.length; thing++) assert.equal(names[thing - 1], `Deh_Actor_${thing - 1}`, `Thing ${thing}`);
});

test("dehextra.txt defines exactly the pool's classes, leaving the next name to the first lazy DSDHacked thing", () => {
  const names = infoNames();
  const pool = names.filter((n) => n.startsWith("Deh_Actor_"));
  assert.deepEqual(dehActorClasses(), pool);
  // [rc4l] d_dehacked.cpp names Thing N past the pool Deh_Actor_<N-1>, so the first lazy name must not already be a class.
  assert.ok(!dehActorClasses().includes(`Deh_Actor_${names.length}`));
});

test("the pool reaches Thing 500, so a wad's DECORATE editor numbers win over its DEHACKED ones", () => {
  // [rc4l] Things past the pool get classes made after DECORATE loads, whose editor numbers would then win and which no mod can replace (UZDoom's behaviour, decided against).
  assert.equal(infoNames().length, 500);
});
