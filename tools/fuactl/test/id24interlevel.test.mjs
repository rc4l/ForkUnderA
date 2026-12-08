import { test } from "node:test";
import assert from "node:assert/strict";
import { parseReport, judgeScreen, judgeMusic, judgeFallback, buildInterlevelPk3, ANIMS, INTERLEVEL, BROKEN, UMAPINFO, MUSIC } from "../scenarios/id24interlevel.mjs";

const reportOf = (lump, screen) => `interlevel "${lump}" background "INTERPIC" music "${MUSIC}"\n` +
  ANIMS.map((a) => `anim ${a.id} ${a[screen] ? 'frame 0 "M_SKULL1"' : "hidden"}`).join("\n");

test("fua_interlevel's report reads as the lump and each anim's frame", () => {
  const r = parseReport('interlevel "ZXEXIT" background "INTERPIC" music "ZXILMUS"\nanim 1.1 frame 1 "M_SKULL2"\nanim 1.2 hidden');
  assert.deepEqual(r, { lump: "ZXEXIT", background: "INTERPIC", music: "ZXILMUS", none: false, anims: { "1.1": 1, "1.2": null } });
  assert.equal(parseReport("interlevel none").none, true);
  assert.equal(parseReport("Unknown command \"fua_interlevel\"").lump, null);
});

test("each screen passes with its own anims and fails on another's", () => {
  assert.deepEqual(judgeScreen(parseReport(reportOf("ZXEXIT", "tally")), "tally", "ZXEXIT"), []);
  assert.deepEqual(judgeScreen(parseReport(reportOf("ZXENTER", "entering")), "entering", "ZXENTER"), []);
  const wrong = judgeScreen(parseReport(reportOf("ZXEXIT", "entering")), "tally", "ZXEXIT");
  assert.ok(wrong.some((f) => /anim 2\.1 is hidden on the tally screen/.test(f)), wrong.join("; "));
  assert.deepEqual(judgeScreen(parseReport("interlevel none"), "tally", "ZXEXIT"), ['the tally screen shows no interlevel, not "ZXEXIT"']);
  assert.deepEqual(judgeScreen(parseReport("Unknown command"), "tally", "ZXEXIT"), ['the tally screen shows nothing fua_interlevel knows, not "ZXEXIT"']);
  assert.deepEqual(judgeScreen(parseReport('interlevel "ZXEXIT" background "B" music "M"'), "tally", "ZXEXIT").length, ANIMS.length);
});

test("the music passes by name in any case", () => {
  assert.deepEqual(judgeMusic(`music "zxilmus" order 0`, MUSIC), []);
  assert.deepEqual(judgeMusic(`music "D_DM2INT" order 0`, MUSIC), [`the intermission plays "D_DM2INT", not "${MUSIC}"`]);
  assert.match(judgeMusic("", MUSIC)[0], /fua_music reported nothing/);
});

test("a refused lump passes only as the plain tally with its reason", () => {
  const why = "Failed to parse intermission anim definition ZXBROKEN: Texture ZXNOPIC not found!";
  assert.deepEqual(judgeFallback(parseReport("interlevel none"), why), []);
  assert.deepEqual(judgeFallback(parseReport("interlevel none"), ""), ["nothing says why ZXBROKEN was refused"]);
  assert.match(judgeFallback(parseReport('interlevel "ZXBROKEN" background "B" music "M"'), why)[0], /shows "ZXBROKEN"/);
});

test("the pk3 carries the maps, UMAPINFO's anims and the lumps", () => {
  const text = buildInterlevelPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "maps/MAP02.wad", "maps/MAP03.wad", "umapinfo.txt", "zxexit.json", "zxenter.json", "zxbroken.json", `music/${MUSIC.toLowerCase()}.mid`]) assert.ok(text.includes(name), name);
  assert.match(UMAPINFO, /exitanim = "ZXEXIT"/);
  assert.match(UMAPINFO, /enteranim = "ZXENTER"/);
  const def = JSON.parse(INTERLEVEL);
  assert.equal(def.type, "interlevel");
  assert.equal(def.data.layers.flatMap((l) => l.anims).length, ANIMS.length);
  assert.equal(JSON.parse(BROKEN).data.backgroundimage, "ZXNOPIC");
});
