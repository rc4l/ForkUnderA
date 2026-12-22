// [Doruk-Aksoy] The DECORATE-gap scenario: one check actor and two markers per check, and the judge's reading of a world.
import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, LIVE, LIVE_SPOT, liveFor, checkClass, checksFor, buildDecorate, buildMap, checkSpot, judgeWorld, judgeLive, judgeSave, actorDef, judgeUzdoomLog, judgeWarnings, runInUzdoom, NEW_FLAGS, checkDecorate, ROOM_SIZE, ROOM_HEIGHT, MODEL_TEXT } from "../scenarios/decorateuzdoom.mjs";
import { compareOfflineAndOnline } from "../src/template.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("every check has its actor, both markers and a doomednum the map places", () => {
  const decorate = buildDecorate();
  const map = buildMap();
  for (const c of CHECKS) {
    assert.match(decorate, new RegExp(`actor ${checkClass(c)} \\d+\\n`), c.id);
    assert.match(decorate, new RegExp(`actor ZxPass_${c.id}\\n`), c.id);
    assert.match(decorate, new RegExp(`actor ZxFail_${c.id}\\n`), c.id);
    // [Doruk-Aksoy] Something spawns each marker the judge looks for, and no label is the keyword Fail.
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxPass_${c.id}"`), c.id);
    assert.match(decorate, new RegExp(`A_SpawnItemEx\\("ZxFail_${c.id}"`), c.id);
    assert.doesNotMatch(decorate, /^\t(Fail|Pass):$/m);
    const num = Number(new RegExp(`actor ${checkClass(c)} (\\d+)`).exec(decorate)[1]);
    assert.ok(map.things.some((t) => t.type === num), `${c.id} is placed`);
  }
});

// [Doruk-Aksoy] UZDoom renames a second class of a name and stopped loading on the shadow checks' repeated ones, so only dupclass's twin may repeat.
test("no class is defined twice but dupclass's twin, in either build", () => {
  for (const withFua of [true, false]) {
    const names = [...buildDecorate({ withFua }).matchAll(/^actor (\S+)/gm)].map((m) => m[1]);
    assert.deepEqual(names.filter((n, i) => names.indexOf(n) !== i), ["ZxDupTwin"], `withFua ${withFua}`);
  }
});

test("check ids are unique and every spot is inside the room", () => {
  assert.equal(new Set(CHECKS.map((c) => c.id)).size, CHECKS.length);
  CHECKS.forEach((_, i) => {
    const { x, y } = checkSpot(i);
    assert.ok(x > 0 && x < ROOM_SIZE && y > 0 && y < ROOM_HEIGHT - 64, `${x},${y}`);
  });
});

test("UZDoom's build leaves out what only ours has", () => {
  const fua = CHECKS.filter((c) => c.fua);
  assert.ok(fua.length > 0);
  const decorate = buildDecorate({ withFua: false });
  for (const c of fua) assert.doesNotMatch(decorate, new RegExp(checkClass(c)));
  assert.doesNotMatch(decorate, /A_fua_/);
  assert.equal(checksFor(false).length, CHECKS.length - fua.length);
});

test("actorDef writes a line a property and a state, labels a tab in", () => {
  assert.equal(actorDef("A", ["+SOLID"], ["TNT1 A 1", "Next:", "Stop"], 5),
    "actor A 5\n{\n\t+SOLID\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 1\n\tNext:\n\t\tStop\n\t}\n}\n");
});

// [Doruk-Aksoy] A world where every check passed, with the rows the translation and scale checks read.
function passingWorld() {
  const actors = CHECKS.map((c) => ({ c: `ZxPass_${c.id}` }));
  actors.push({ c: "ZxChk_transnone", tr: 0, sx: 1, sy: 1 });
  actors.push({ c: "ZxChk_transreset", tr: 0x10007, sx: 1, sy: 1 });
  actors.push({ c: "ZxTransTwin", tr: 0x10007 });
  actors.push({ c: "ZxChk_setscale", tr: 0, sx: 2, sy: 0 });
  return actors;
}

test("a translation or scale check with no row, or a row without the field, is a fault", () => {
  const noRow = passingWorld().filter((a) => a.c !== "ZxChk_setscale");
  assert.ok(judgeWorld(noRow).some((f) => /^setscale: no row/.test(f)));
  const noField = passingWorld();
  delete noField.find((a) => a.c === "ZxChk_setscale").sy;
  delete noField.find((a) => a.c === "ZxChk_transreset").tr;
  const faults = judgeWorld(noField);
  assert.ok(faults.some((f) => /^setscale: scale 2xundefined/.test(f)));
  assert.ok(faults.some((f) => /^transreset: translation undefined/.test(f)));
});

test("a world where every check passed has no fault", () => {
  assert.deepEqual(judgeWorld(passingWorld()), []);
});

test("a fail marker, a missing marker, and wrong rows are each named", () => {
  const world = passingWorld().filter((a) => a.c !== "ZxPass_clamp" && a.c !== "ZxPass_minmax");
  world.push({ c: "ZxFail_clamp" });
  world.find((a) => a.c === "ZxChk_transnone").tr = 0x10007;
  world.find((a) => a.c === "ZxChk_transreset").tr = 0;
  world.find((a) => a.c === "ZxChk_setscale").sy = 2;
  const faults = judgeWorld(world);
  assert.ok(faults.some((f) => /^clamp .*failed/.test(f)));
  assert.ok(faults.some((f) => /^minmax .*left no marker/.test(f)));
  assert.ok(faults.some((f) => /^transnone: translation/.test(f)));
  assert.ok(faults.some((f) => /^transreset: translation 0, not the class's/.test(f)));
  assert.ok(faults.some((f) => /^setscale: scale 2x2/.test(f)));
});

test("the class-translation check without its twin is a fault, and UZDoom's judge skips it", () => {
  const world = passingWorld().filter((a) => a.c !== "ZxTransTwin");
  assert.ok(judgeWorld(world).some((f) => /transreset: no twin/.test(f)));
  assert.ok(!judgeWorld(world, { withFua: false }).some((f) => /transreset/.test(f)));
});

test("offline and online results are joined", async () => {
  const r = await compareOfflineAndOnline({}, { offline: async () => ({ lines: ["a"], failed: 1 }), online: async () => ({ lines: ["b", "c"], failed: 0 }) });
  assert.deepEqual(r, { lines: ["a", "b", "c"], failed: 1 });
});

test("the live actors are spawned by script 1 at a spot of their own, and UZDoom's build leaves out ours", () => {
  const decorate = buildDecorate();
  for (const l of LIVE) assert.match(decorate, new RegExp(`actor ${l.cls}\n`));
  assert.ok(buildMap().things.some((t) => t.id === LIVE_SPOT));
  assert.equal(liveFor(false).length, LIVE.filter((l) => !l.fua).length);
  assert.doesNotMatch(buildDecorate({ withFua: false }), /ZxLiveReset/);
});

// [Doruk-Aksoy] Each colour style's DECORATE-named reference and the actor A_SetRenderStyle turned to it, sharing a style.
const COLOUR_ROWS = ["Multiply", "ColorBlend", "ColorAdd"].flatMap((n, i) => [{ c: `ZxLive${n}Ref`, style: 20 + i }, { c: `ZxLive${n}`, style: 20 + i }]);

test("the live judge wants a colour style set by A_SetRenderStyle to be its DECORATE name's", () => {
  const rows = COLOUR_ROWS.map((r) => (r.c === "ZxLiveColorAdd" ? { ...r, style: 99 } : r));
  assert.ok(judgeLive(rows).some((f) => /^ZxLiveColorAdd: .*not drawn as ColorAdd/.test(f)));
  assert.ok(!judgeLive(COLOUR_ROWS).some((f) => /^ZxLive(Multiply|ColorBlend|ColorAdd)\b/.test(f)));
});

test("the live judge wants each change held and a client's rows like the server's", () => {
  const good = [{ c: "ZxLiveNone", tr: 0, sx: 1, sy: 1 }, { c: "ZxLiveReset", tr: 0x30007, sx: 1, sy: 1 }, { c: "ZxLiveScale", tr: 0, sx: 2, sy: 0 },
    { c: "ZxLiveAddRef", style: 5 }, { c: "ZxLiveStyle", alpha: 0.25, style: 5 }, { c: "ZxLiveFriend", fl: 0x8000000 }, { c: "ZxLiveLink", fl: 0x18 },
    { c: "ZxLiveCount", fl: 0x800000 }, { c: "ZxLiveCopy", sprite: "BON2C" }, { c: "ZxLiveOffset", sox: 12, soy: -6 },
    { c: "ZxLiveView", vyaw: 30, vpitch: -20, vroll: 45 }, { c: "ZxLiveViewMaster", vyaw: 320, vroll: 345 }, { c: "ZxLiveViewClamp", vpitch: 89 },
    { c: "ZxLiveSpriteAngle", sang: 225, srot: 30 }, { c: "ZxLiveSpriteMaster", srot: -60 }, { c: "ZxLiveVisible", vang0: -10, vang1: 45, vpit0: -30, vpit1: 40 }, { c: "ZxLiveVisibleMaster", vpit0: -5, vpit1: 15 }, { c: "ZxLiveModel", mdl: MODEL_TEXT }, { c: "ZxLiveIceRef", tr: 0x30007 }, { c: "ZxLiveBeast", tr: 0x30007 },
    ...COLOUR_ROWS];
  assert.deepEqual(judgeLive(good), []);
  // [Doruk-Aksoy] The morph row is judged by its beast, which must hold the Ice reference's translation on the server and every client.
  const plainBeast = good.map((r) => (r.c === "ZxLiveBeast" ? { ...r, tr: 0 } : r));
  assert.ok(judgeLive(plainBeast).some((f) => /^ZxLiveBeast: tr 0, not the morphee's Ice translation$/.test(f)));
  assert.ok(judgeLive(plainBeast, good).some((f) => /^ZxLiveBeast: unlike the server's \(tr 0, server 196615\)$/.test(f)));
  assert.ok(judgeLive(good.filter((r) => r.c !== "ZxLiveBeast")).some((f) => /^ZxLiveBeast: not held$/.test(f)));
  assert.deepEqual(judgeLive(good, good), []);
  const stale = good.map((r) => (r.c === "ZxLiveNone" ? { ...r, tr: 0x30007 } : r));
  assert.ok(judgeLive(stale, good).some((f) => /ZxLiveNone: translation 196615, scale 1x1, not translation 0/.test(f)));
  assert.ok(judgeLive(stale, good).some((f) => /ZxLiveNone: unlike the server's/.test(f)));
  assert.ok(judgeLive(good.slice(1)).some((f) => /ZxLiveNone: not held/.test(f)));
  assert.ok(judgeLive(good, good.slice(0, 2)).some((f) => /ZxLiveScale: unlike the server's/.test(f)));
  const plain = good.map((r) => (r.c === "ZxLiveStyle" ? { ...r, style: 1 } : r.c === "ZxLiveCount" ? { ...r, fl: 0xc00000 } : r));
  assert.ok(judgeLive(plain).some((f) => /ZxLiveStyle: alpha 0.25, style 1, not alpha 0.25 drawn as Add/.test(f)));
  assert.ok(judgeLive(plain).some((f) => /ZxLiveCount: fl 12582912, not COUNTITEM alone/.test(f)));
  assert.ok(judgeLive(good, plain).some((f) => /ZxLiveStyle: unlike the server's/.test(f)));
  const ghosted = good.map((r) => (r.c === "ZxLiveFriend" ? { ...r, fl: r.fl | 0x8 } : r));
  assert.deepEqual(judgeLive(ghosted, good), [], "a snapshot client's NOSECTOR is not the change under test");
  const unfriendly = good.map((r) => (r.c === "ZxLiveFriend" ? { ...r, fl: 0 } : r));
  assert.ok(judgeLive(good, unfriendly).some((f) => /ZxLiveFriend: unlike the server's \(fl 134217728, server 0\)/.test(f)));
  const uncopied = good.map((r) => (r.c === "ZxLiveCopy" ? { ...r, sprite: "TNT1A" } : r));
  assert.ok(judgeLive(uncopied, good).some((f) => /ZxLiveCopy: sprite TNT1A, not sprite BON2C/.test(f)));
  assert.ok(judgeLive(uncopied, good, { snapshot: true }).some((f) => /ZxLiveCopy: sprite TNT1A, not sprite BON2C/.test(f)), "a snapshot client is held to a copied sprite, which its props carry");
  const unturned = good.map((r) => (r.c === "ZxLiveViewMaster" ? { c: r.c } : r.c === "ZxLiveOffset" ? { ...r, soy: 6 } : r));
  assert.ok(judgeLive(unturned, good).some((f) => /ZxLiveViewMaster: .*not view angles -40, 0, -15/.test(f)));
  assert.ok(judgeLive(unturned, good).some((f) => /ZxLiveOffset: .*not sprite offset 12, -6/.test(f)));
  const unspun = good.map((r) => (r.c === "ZxLiveSpriteMaster" ? { c: r.c } : r));
  assert.ok(judgeLive(unspun, good).some((f) => /ZxLiveSpriteMaster: .*not sprite rotation -60/.test(f)));
  // [Doruk-Aksoy] A client that missed A_SetVisibleRotation, or kept the end angle VRF_NOANGLEEND should not have.
  const unmasked = good.map((r) => (r.c === "ZxLiveVisibleMaster" ? { c: r.c } : r.c === "ZxLiveVisible" ? { ...r, vang1: 20 } : r));
  assert.ok(judgeLive(unmasked, good).some((f) => /ZxLiveVisibleMaster: .*not visible pitch -5..15/.test(f)));
  assert.ok(judgeLive(unmasked, good).some((f) => /ZxLiveVisible: .*not visible range -10..45, -30..40/.test(f)));
  // [Doruk-Aksoy] A client that missed A_ChangeModel's send, or holds another spec.
  const unchanged = good.map((r) => (r.c === "ZxLiveModel" ? { c: r.c } : r));
  assert.ok(judgeLive(unchanged, good).some((f) => /^ZxLiveModel: mdl undefined, not slot 1 hidden, skin BROWN1, USEACTORROLL$/.test(f)));
  const other = good.map((r) => (r.c === "ZxLiveModel" ? { c: r.c, mdl: MODEL_TEXT.replace("F\t1\t64", "F\t0\t0") } : r));
  assert.ok(judgeLive(other, good).some((f) => /^ZxLiveModel: unlike the server's/.test(f)));
});

// [Kaori-Chani] At level 3 a client's ZxLiveLink is a mirror, held to the server's NOSECTOR and not to the NOBLOCKMAP the module sets.
test("the live judge at level 3 holds a client's linked actor to NOSECTOR alone", () => {
  const good = [{ c: "ZxLiveNone", tr: 0, sx: 1, sy: 1 }, { c: "ZxLiveReset", tr: 0x30007, sx: 1, sy: 1 }, { c: "ZxLiveScale", tr: 0, sx: 2, sy: 0 },
    { c: "ZxLiveAddRef", style: 5 }, { c: "ZxLiveStyle", alpha: 0.25, style: 5 }, { c: "ZxLiveFriend", fl: 0x8000000 }, { c: "ZxLiveLink", fl: 0x218 },
    { c: "ZxLiveCount", fl: 0x800000 }, { c: "ZxLiveCopy", sprite: "BON2C" }, { c: "ZxLiveOffset", sox: 12, soy: -6 },
    { c: "ZxLiveView", vyaw: 30, vpitch: -20, vroll: 45 }, { c: "ZxLiveViewMaster", vyaw: 320, vroll: 345 }, { c: "ZxLiveViewClamp", vpitch: 89 },
    { c: "ZxLiveSpriteAngle", sang: 225, srot: 30 }, { c: "ZxLiveSpriteMaster", srot: -60 }, { c: "ZxLiveVisible", vang0: -10, vang1: 45, vpit0: -30, vpit1: 40 }, { c: "ZxLiveVisibleMaster", vpit0: -5, vpit1: 15 }, { c: "ZxLiveModel", mdl: MODEL_TEXT }, { c: "ZxLiveIceRef", tr: 0x30007 }, { c: "ZxLiveBeast", tr: 0x30007 },
    ...COLOUR_ROWS];
  const mirror = good.map((r) => (r.c === "ZxLiveLink" ? { ...r, fl: 0x1208 } : r));
  assert.deepEqual(judgeLive(mirror, good, { level: 3 }), []);
  assert.ok(judgeLive(mirror, good).some((f) => /ZxLiveLink: fl 4616, not NOBLOCKMAP and NOSECTOR/.test(f)), "below level 3 the row is the legacy copy's");
  const unhidden = good.map((r) => (r.c === "ZxLiveLink" ? { ...r, fl: 0x1200 } : r));
  assert.deepEqual(judgeLive(unhidden, good, { level: 3 }), ["ZxLiveLink: fl 4608, not NOSECTOR", "ZxLiveLink: unlike the server's (fl 4608, server 536)"]);
  assert.deepEqual(judgeLive(good, null, { level: 3 }), [], "the server's own world keeps the full check");
});

test("UZDoom's log judge wants a pass line for every shared check", () => {
  const shared = checksFor(false);
  const all = shared.map((c) => `zxcheck ${c.id} pass`).join("\n");
  assert.deepEqual(judgeUzdoomLog(all), []);
  const one = shared[0];
  assert.deepEqual(judgeUzdoomLog(all.replace(`zxcheck ${one.id} pass`, `zxcheck ${one.id} fail`)), [`${one.id} (${one.what}) failed`]);
  assert.deepEqual(judgeUzdoomLog(all.replace(`zxcheck ${one.id} pass`, "")), [`${one.id} (${one.what}) logged nothing`]);
  assert.equal(judgeUzdoomLog("").length, shared.length);
});

// [Doruk-Aksoy] Each mark's warning as the engine prints it.
const WARNING_TEXT = { ambiguous: "Self pointer used in ambiguous context; VM execution may abort!", sound: "Unknown sound 'zx/nosuchsound'", colour: "'zxnotacolour' is not a colour" };

// [Doruk-Aksoy] A log with the warning each line of decorate is marked for.
const warningsFor = (decorate) => decorate.split("\n").flatMap((line, i) => {
  const kind = /\/\/ zxwarn (\w+)/.exec(line)?.[1];
  return WARNING_TEXT[kind] ? [`Script warning, "decorateuzdoom-uz.pk3:decorate.txt" line ${i + 1}:`, WARNING_TEXT[kind]] : [];
}).join("\n");

test("the warning judge wants the marked warning on each line marked for one and no ambiguous-self one on a line marked none", () => {
  const decorate = buildDecorate();
  const lines = decorate.split("\n");
  const warnedLines = lines.filter((l) => /\/\/ zxwarn (ambiguous|sound|colour)/.test(l)).length;
  assert.ok(warnedLines > 0);
  const soundLine = lines.findIndex((l) => l.includes("// zxwarn sound")) + 1;
  assert.ok(soundLine > 0);
  const swapped = warningsFor(decorate).replace(WARNING_TEXT.sound, WARNING_TEXT.colour);
  assert.match(judgeWarnings(decorate, swapped).join(), new RegExp(`line ${soundLine} has no unknown-sound warning`));
  const log = warningsFor(decorate);
  assert.deepEqual(judgeWarnings(decorate, log), []);
  assert.deepEqual(judgeWarnings(decorate, log.replace("Script", "\x1cGScript")), []);
  const first = lines.findIndex((l) => l.includes("// zxwarn ambiguous")) + 1;
  assert.match(judgeWarnings(decorate, log.replace(`line ${first}:`, "line 0:")).join(), new RegExp(`line ${first} has no ambiguous-self warning`));
  assert.equal(judgeWarnings(decorate, "").length, warnedLines);
  // [Doruk-Aksoy] A line marked none must stay unwarned, and an unmarked line is never judged.
  const marked = `${decorate}\n${"\t"}A_Log("x") // zxwarn none\n`;
  const none = marked.split("\n").length - 1;
  const extra = `${log}\nScript warning, "x.pk3:decorate.txt" line ${none}:\nSelf pointer used in ambiguous context; VM execution may abort!`;
  assert.match(judgeWarnings(marked, extra).join(), new RegExp(`line ${none} has an ambiguous-self warning it should not`));
  assert.deepEqual(judgeWarnings(decorate, `${log}\nScript warning, "x.pk3:decorate.txt" line 1:\nSelf pointer used in ambiguous context`), []);
});

test("the UZDoom run hands it the pk3 without our checks and judges its log", async () => {
  const fs = await import("node:fs"), os = await import("node:os"), path = await import("node:path");
  const dir = tempDir("duz-test-");
  let asked = null;
  const pass = runInUzdoom({ dir, run: (o) => { asked = o; return [...checksFor(false).map((c) => `zxcheck ${c.id} pass`), warningsFor(buildDecorate({ withFua: false }))].join("\n"); } });
  assert.equal(pass.failed, 0);
  assert.match(pass.line, /^PASS uzdoom: \d+ shared checks pass in UZDoom$/);
  assert.equal(asked.map, "MAP01");
  assert.ok(fs.existsSync(asked.pk3));
  assert.match(asked.chain, /quit$/);
  const fail = runInUzdoom({ dir, run: () => "" });
  assert.equal(fail.failed, 1);
  assert.match(fail.line, /^FAIL uzdoom: /);
  fs.rmSync(dir, { recursive: true, force: true });
});

test("the new-flags check sets and reads every one of UZDoom's gameplay flags", () => {
  const c = CHECKS.find((x) => x.id === "newflags");
  const d = checkDecorate(c);
  for (const f of NEW_FLAGS) {
    assert.ok(d.includes(`\t+${f}\n`), `+${f}`);
    assert.ok(d.includes(`A_CheckFlag("${f}", `), `A_CheckFlag ${f}`);
  }
  assert.equal(new Set(NEW_FLAGS).size, NEW_FLAGS.length);
});

test("a check judged by another actor has no Passed label of its own, and that actor logs the verdict", () => {
  for (const c of CHECKS.filter((x) => x.verdictBy)) {
    assert.ok(!checkDecorate(c).includes("\tPassed:"), c.id);
    assert.ok((c.defs || "").includes(`zxcheck ${c.id} pass`), c.id);
  }
});

test("the NOSAVEGAME judge wants the actor gone after the load and its holder's pointer nulled", () => {
  const row = (c) => ({ c });
  const before = [row("ZxNoSaveHolder"), row("ZxNoSaveKid")];
  const after = [row("ZxNoSaveHolder"), row("ZxNoSaveFreed")];
  assert.deepEqual(judgeSave(before, after), []);
  assert.deepEqual(judgeSave([row("ZxNoSaveHolder")], after), ["the NOSAVEGAME actor was gone before the save"]);
  assert.deepEqual(judgeSave([...before, row("ZxNoSaveFreed")], after), ["the holder lost its pointer before the save"]);
  assert.deepEqual(judgeSave(before, [...after, row("ZxNoSaveKid")]), ["the NOSAVEGAME actor came back from the save"]);
  assert.deepEqual(judgeSave(before, [row("ZxNoSaveFreed")]), ["the holder did not come back from the save"]);
  assert.deepEqual(judgeSave(before, [row("ZxNoSaveHolder")]), ["the holder still points at something after the load"]);
});

test("the pk3's lumps carry UZDoom's CVARINFO kinds, skill factors after '=' and a sized list menu with a coloured StaticText", async () => {
  const { CVARINFO, MAPINFO, MENUDEF, CVARINFO_NOSAVE, CVARINFO_CHEAT } = await import("../scenarios/decorateuzdoom.mjs");
  assert.match(CVARINFO, new RegExp(`^nosave int ${CVARINFO_NOSAVE} = 4;$`, "m"));
  assert.match(CVARINFO, new RegExp(`^server cheat int ${CVARINFO_CHEAT} = 3;$`, "m"));
  assert.match(MAPINFO, /HealthFactor = 0\.5/);
  assert.match(MAPINFO, /ArmorFactor = 0\.5/);
  assert.match(MENUDEF, /Size 640, 400/);
  assert.match(MENUDEF, /StaticText 320, 40, "ZX sized", Gold/);
  assert.ok(CHECKS.some((c) => c.id === "cvarkinds"));
});

test("the attachlight check attaches the GLDEFS light the pk3 defines", async () => {
  const { GLDEFS, ATTACH_DEF, buildDecorateUzdoomPk3 } = await import("../scenarios/decorateuzdoom.mjs");
  assert.match(GLDEFS, new RegExp(`^pointlight ${ATTACH_DEF}$`, "m"));
  assert.ok(buildDecorate({ withFua: false }).includes(`A_AttachLightDef("a", "${ATTACH_DEF}")`));
  assert.ok(buildDecorateUzdoomPk3().toString("latin1").includes("gldefs.txt"));
});

// [Doruk-Aksoy] A late joiner is judged only on the looks the joiner sends carry, every one of them a live check.
test("the late joiner's looks are live checks, and only they are judged", async () => {
  const { JOINER_LOOKS, LIVE } = await import("../scenarios/decorateuzdoom.mjs");
  for (const cls of JOINER_LOOKS) assert.ok(LIVE.some((l) => l.cls === cls), cls);
  const rows = [{ c: "ZxLiveVisible", vang0: -10, vang1: 45, vpit0: -30, vpit1: 40 }];
  const faults = judgeLive(rows, rows, { only: ["ZxLiveVisible"] });
  assert.deepEqual(faults, []);
  assert.deepEqual(judgeLive([], rows, { only: ["ZxLiveVisible"] }), ["ZxLiveVisible: not held"]);
});
