// [Doruk-Aksoy] The FUA_EFFECT templates (effects.mjs, effectspictures.mjs): their maps and DECORATE, reading `fua_dev_effects list`, and the judges of a launch and of the two sides.
import { test } from "node:test";
import assert from "node:assert/strict";
import zlib from "node:zlib";
import { readWad, readPk3, parseUdmf } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { decorateFaults } from "../src/decorate.mjs";
import * as fx from "../scenarios/effects.mjs";
import * as pics from "../scenarios/effectspictures.mjs";

const files = (pk3) => Object.fromEntries(readPk3(pk3).map((f) => [f.name, f.data]));
const textmap = (all, map) => parseUdmf(readWad(all[`maps/${map}.wad`]).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
const row = (cls, kind, x, y, z, frame) => `fxrow ${cls} ${kind} ${x} ${y} ${z} ${frame}`;
const listing = (rows, { adopted = 3, verdicts = [] } = {}) =>
  [`effects: ${rows.length} live, 9 peak, ${adopted} adopted, 0 evicted, on`, ...verdicts.map(([c, v]) => `  ${c}: ${v}, 1 adopted`), ...rows].join("\n");

test("both templates' DECORATE passes the engine's flag table", () => {
  assert.deepEqual(decorateFaults(fx.DECORATE), []);
  assert.deepEqual(decorateFaults(pics.DECORATE), []);
});

test("effects.mjs packs every map, the DECORATE, the light that refuses ZxFxLit and MAPINFO", () => {
  const all = files(fx.buildPk3());
  for (const map of Object.keys(fx.MAPS)) assert.ok(all[`maps/${map}.wad`], map);
  assert.equal(all["decorate.txt"].toString(), fx.DECORATE);
  assert.match(all["gldefs.txt"].toString(), /object ZxFxLit/);
  assert.match(all["mapinfo.txt"].toString(), /map MAP07 "The sky takes a shot, or it explodes there"/);
});

test("only MAP01 and MAP02's middle line removes the marker, and only MAP07 has a sky", () => {
  for (const map of Object.keys(fx.MAPS)) {
    const t = textmap(files(fx.buildPk3([map])), map);
    const middle = t.linedef.find((l) => l.twosided);
    assert.equal(middle.special === SPECIAL.Thing_Remove && middle.missilecross === true, !!fx.MAPS[map].line, map);
    assert.equal(t.sector.every((s) => s.textureceiling === "F_SKY1"), !!fx.MAPS[map].sky, map);
    assert.equal(t.thing.filter((th) => th.type === 1).length, 1, map);
  }
});

test("a listing gives its header's counts, each class's verdict and each row", () => {
  const got = fx.parseEffects(listing([row("ZxFxSpark", "record", 1019.5, 256, 0, "BAL1C")], { verdicts: [["ZxFxSpark", "effect"], ["ZxFxAcs", "actor"]] }));
  assert.equal(got.listed, true);
  assert.equal(got.adopted, 3);
  assert.deepEqual(got.verdicts, { ZxFxSpark: "effect", ZxFxAcs: "actor" });
  assert.deepEqual(got.judged, ["ZxFxSpark", "ZxFxAcs"]);
  assert.deepEqual(got.rows, [{ cls: "ZxFxSpark", kind: "record", x: 1019.5, y: 256, z: 0, frame: "BAL1C" }]);
  assert.deepEqual(fx.parseEffects("Unknown command"), { listed: false, adopted: 0, live: {}, verdicts: {}, judged: [], rows: [] });
});

test("MAP01 passes a record at the wall in its Death frame on, and an actor off", () => {
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing([row("ZxFxSpark", "record", 1021, 256, 32, "BAL1C")])), true), []);
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing([row("ZxFxSpark", "actor", 1019, 256, 32, "BAL1C")], { adopted: 0 })), false), []);
});

test("a launch names a missing header, a missing class, a wrong count, kind, frame or spot, and a class still standing", () => {
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(""), true), ["fua_dev_effects printed no header"]);
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing([])), true), ["no ZxFxSpark"]);
  const two = [row("ZxFxSpark", "actor", 600, 256, 32, "BAL1A"), row("ZxFxSpark", "record", 1021, 256, 32, "BAL1C")];
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing(two)), true), ["2 of ZxFxSpark, not 1", "ZxFxSpark is actor, record, not record",
    "ZxFxSpark shows BAL1A, not BAL1C", "ZxFxSpark at x 600, not in 1012..1024"]);
  assert.deepEqual(fx.effectFaults("MAP04", fx.parseEffects(listing([row("ZxFxGrenade", "record", 700, 256, 0, "BAL1C"), row("ZxFxDrop", "record", 128, 256, 40, "BAL1A")])), true),
    ["ZxFxDrop at z 40, not in 0..0"]);
  assert.deepEqual(fx.effectFaults("MAP07", fx.parseEffects(listing([row("ZxFxSkyShot", "record", 300, 256, 100, "BAL1A"), row("ZxFxSkyExplode", "record", 300, 256, 126, "BAL1C")])), true),
    ["ZxFxSkyShot still stands (1)"]);
});

test("MAP06 wants each refused class an actor and judged one, and the named puff an actor beside the record", () => {
  const rows = [...fx.REFUSED.map((c, i) => row(c, "actor", 128 + i * 48, 256, 32, "BAL1A")), row("ZxFxPuff", "actor", 512, 128, 0, "BAL1A"), row("ZxFxPuff", "record", 512, 384, 0, "BAL1B")];
  const verdicts = fx.MAPS.MAP06.refused.map((c) => [c, "actor"]);
  assert.deepEqual(fx.effectFaults("MAP06", fx.parseEffects(listing(rows, { verdicts })), true), []);
  const lax = verdicts.map(([c], i) => [c, i === 5 ? "effect" : "actor"]);
  assert.deepEqual(fx.effectFaults("MAP06", fx.parseEffects(listing(rows.map((r) => r.replace(/ZxFxPuff record/, "ZxFxPuff actor")), { verdicts: lax })), true),
    ["ZxFxPuff is actor, actor, not actor, record", "ZxFxSpecialArg judged effect, not refused"]);
});

test("a launch fails adopting none with fua_effects on, or any with it off", () => {
  const rows = [row("ZxFxSpark", "record", 1021, 256, 32, "BAL1C")];
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing(rows, { adopted: 0 })), true), ["adopted none"]);
  assert.deepEqual(fx.effectFaults("MAP01", fx.parseEffects(listing(rows.map((r) => r.replace("record", "actor")))), false), ["adopted 3 with fua_effects 0"]);
});

test("MAP19 wants a full pool with every steady effect in it and the burst's classes level, and an empty one with fua_effects 0", () => {
  const pool = (steady, burst) => fx.parseEffects(["effects: 9 live, 9 peak, 9 adopted, 9 evicted, on", `  ZxFxSteady: effect, 3000 adopted, ${steady} live`,
    ...burst.map((n, k) => `  ZxFxBurst${k}: effect, 3000 adopted, ${n} live`)].join("\n"));
  const rest = fx.POOL_CAP - fx.STEADY, each = Math.floor(rest / fx.BURST_CLASSES);
  const level = Array.from({ length: fx.BURST_CLASSES }, (_, k) => each + (k < rest % fx.BURST_CLASSES ? 1 : 0));
  assert.ok(fx.STEADY + fx.BURST_CLASSES * fx.BURST_EACH > fx.POOL_CAP);
  assert.deepEqual(fx.crowdFaults(pool(fx.STEADY, level), true), []);
  assert.deepEqual(fx.crowdFaults(pool(0, level.map(() => 0)), false), []);
  assert.deepEqual(fx.crowdFaults(pool(2340, [3000, ...level.slice(1)]), true), ["2340 steady effects are left, not 3000",
    `the pool holds ${2340 + rest - level[0] + 3000}, not ${fx.POOL_CAP}`, `the burst's classes are left ${[3000, ...level.slice(1)].join(", ")}`]);
});

test("the two sides agree within NEAR, frames compared but for looping classes", () => {
  const on = [{ cls: "A", x: 100, y: 0, z: 0, frame: "BAL1C" }, { cls: "L", x: 0, y: 0, z: 0, frame: "BAL1A" }];
  const near = [{ cls: "A", x: 100 + fx.NEAR, y: 0, z: 0, frame: "BAL1C" }, { cls: "L", x: 0, y: 0, z: 0, frame: "BAL1B" }];
  assert.deepEqual(fx.sideFaults(on, near, new Set(["L"])), []);
  assert.deepEqual(fx.sideFaults(on, near), ["L shows BAL1A on, BAL1B off"]);
  assert.deepEqual(fx.sideFaults(on, [{ ...near[0], x: 100 + fx.NEAR + 1 }, near[1]], new Set(["L"])), [`A at (100, 0, 0) on, (${101 + fx.NEAR}, 0, 0) off`]);
  assert.deepEqual(fx.sideFaults(on, [near[1]], new Set(["L"])), ["A: 1 with fua_effects on, 0 off"]);
});

test("MAP09 places an effect on the effects' stream, MAP10 a refused one on the game's, and MAP06 alone reloads", () => {
  const types = (map) => textmap(files(fx.buildPk3([map])), map).thing.map((t) => t.type);
  assert.ok(types("MAP09").includes(20518) && types("MAP10").includes(20519));
  assert.match(fx.DECORATE, /ZxFxLookDraws 20518[\s\S]*FRandom\[ZxFxLook\][\s\S]*ZxFxGameDraws 20519[\s\S]*A_Explode[\s\S]*FRandom\[ZxFxGame\]/);
  assert.deepEqual(fx.MAPS.MAP09.draws, { moved: [], held: ["ZxFxLook"] });
  assert.deepEqual(fx.MAPS.MAP10.draws, { moved: ["ZxFxGame"], held: [] });
  assert.deepEqual(Object.keys(fx.MAPS).filter((m) => fx.MAPS[m].apart), ["MAP08", "MAP09", "MAP19"]);
  assert.ok(fx.MAPS.MAP06.refused.includes("ZxFxRefusedChild"));
  assert.deepEqual(Object.keys(fx.MAPS).filter((m) => fx.MAPS[m].reload), ["MAP06"]);
});

test("a stream named to move must, one named to hold must not, and a stream the dump lacks is named", () => {
  const at = (name, i, u = 7) => ({ c: zlib.crc32(name), i, u });
  const draws = { moved: ["Game"], held: ["Look"] };
  const first = { rngs: [at("Game", 0), at("Look", 0)] };
  assert.deepEqual(fx.drawFaults(draws, first, { rngs: [at("Game", 3), at("Look", 0)] }), []);
  assert.deepEqual(fx.drawFaults(draws, first, { rngs: [at("Game", 0, 9), at("Look", 0)] }), []);
  assert.deepEqual(fx.drawFaults(draws, first, { rngs: [at("Game", 0), at("Look", 2)] }), ["Game never moved", "Look moved"]);
  assert.deepEqual(fx.drawFaults(draws, null, { rngs: [] }), ["no stream Game", "no stream Look"]);
});

test("after a reload each class is listed once, every refusal holds, and with effects on a record stands", () => {
  const verdicts = fx.REFUSED.map((c) => [c, "actor"]);
  const rec = [row("ZxFxPuff", "record", 512, 384, 0, "BAL1B")];
  assert.deepEqual(fx.reloadFaults(fx.parseEffects(listing(rec, { verdicts })), true), []);
  assert.deepEqual(fx.reloadFaults(fx.parseEffects(listing([], { verdicts })), false), []);
  assert.deepEqual(fx.reloadFaults(fx.parseEffects(""), true), ["after a wad_reload: fua_dev_effects printed no header"]);
  const twice = [...verdicts, ["ZxFxAcs", "actor"]].map(([c], i) => [c, i === 1 ? "effect" : "actor"]);
  assert.deepEqual(fx.reloadFaults(fx.parseEffects(listing([], { verdicts: twice })), true),
    ["after a wad_reload: ZxFxAcs listed twice", "after a wad_reload: ZxFxExplode judged effect, not refused", "after a wad_reload: no record"]);
});

test("MAP11 places the range, sight and sound effects, packs the sound, and refuses both looping classes", () => {
  const all = files(fx.buildPk3(["MAP11"]));
  assert.deepEqual(textmap(all, "MAP11").thing.map((t) => t.type).filter((t) => t >= 20521), [20521, 20522, 20523, 20524]);
  assert.match(all["sndinfo.txt"].toString(), /zx\/fxnoise ZXFXNOIS/);
  assert.ok(all["sounds/zxfxnois.lmp"]);
  assert.deepEqual(fx.MAPS.MAP11.refused, ["ZxFxLoopSound", "ZxFxLoopFlag"]);
});

test("MAP12 and MAP18 alone carry scripts, MAP12's named, its cosmetic one jumping past its SetActorState to its Terminate", () => {
  for (const map of Object.keys(fx.MAPS)) {
    const lumps = readWad(files(fx.buildPk3([map]))[`maps/${map}.wad`]);
    assert.equal(lumps.some((l) => l.name === "BEHAVIOR"), map === "MAP12" || map === "MAP18", map);
  }
  const behavior = readWad(files(fx.buildPk3(["MAP12"]))["maps/MAP12.wad"]).find((l) => l.name === "BEHAVIOR").data;
  assert.equal(behavior.toString("latin1", 0, 4), "ACSE");
  for (const s of fx.SCRIPTS) assert.ok(behavior.includes(s.name, 0, "latin1"), s.name);
  const code = fx.SCRIPTS[0].code(0);
  const jump = code.indexOf(79) + 1;
  assert.equal(code[jump], 8 + 4 * (code.length - 1));
  assert.equal(code.at(-1), 1);
  assert.deepEqual(fx.MAPS.MAP12.refused, ["ZxFxScriptWaits", "ZxFxScriptOther", "ZxFxScriptSpawner"]);
  assert.deepEqual(fx.MAPS.MAP12.draws, { moved: [], held: ["ZxFxShown"] });
});

test("MAP13 spawns the floating effect at 96, the token effect and each token refusal", () => {
  assert.ok(textmap(files(fx.buildPk3(["MAP13"])), "MAP13").thing.some((t) => t.type === 20529));
  assert.match(fx.DECORATE, /ZxFxFloaty", 0, 0, 96\)/);
  for (const cls of fx.MAPS.MAP13.refused) assert.match(fx.DECORATE, new RegExp(`A_SpawnItemEx\\("${cls}"`), cls);
  assert.deepEqual(fx.MAPS.MAP13.want.find((w) => w.cls === "ZxFxFloaty").z, [96, 96]);
});

test("MAP18 spawns the user-variable effect by script, gives it 7 and drops its tid, and drops the wet one over swimmable water", () => {
  const all = files(fx.buildPk3(["MAP18"]));
  const behavior = readWad(all["maps/MAP18.wad"]).find((l) => l.name === "BEHAVIOR").data;
  for (const s of fx.USER_STRINGS) assert.ok(behavior.includes(s, 0, "latin1"), s);
  const code = fx.USER_SCRIPTS[0].code;
  // [Doruk-Aksoy] Thing_ChangeTID(70, 0) as LSPEC2, then Terminate.
  assert.deepEqual(code.slice(-7), [3, 70, 3, 0, 5, 176, 1]);
  assert.match(fx.DECORATE, /var int user_go;/);
  assert.match(fx.DECORATE, /A_JumpIf\(waterlevel > 2, "Wet"\)/);
  const map = textmap(all, "MAP18");
  assert.ok(map.thing.some((t) => t.type === 20544));
  assert.ok(map.linedef.some((l) => l.special === 160 && l.arg1 === 2), "a swimmable Sector_Set3DFloor");
});

test("a wanted sound must play within a unit of its spot", () => {
  const want = [{ name: fx.NOISE, x: 512, y: 256 }];
  assert.deepEqual(fx.soundFaults(want, `${fx.NOISE} at (512.00000, 0.00000, 256.00000), channel 2\n1 sounds playing`), []);
  assert.deepEqual(fx.soundFaults(want, `${fx.NOISE} at (64.00000, 41.00000, 64.00000), channel 2`), [`${fx.NOISE} plays at (64, 64), not (512, 256)`]);
  assert.deepEqual(fx.soundFaults(want, "0 sounds playing"), [`plays no ${fx.NOISE}`]);
});

test("the sides set fua_effects from the command line, and the netgame runs on MAP08 alone", () => {
  assert.deepEqual(fx.SIDES.map((s) => s.launchCvars.fua_effects), [1, 0]);
  assert.ok(fx.CONFIGS.every((c) => c.maps.join() === "MAP08"));
});

test("effectspictures packs its effects, the bare room none, and every box names sides it has", () => {
  const things = (pk3) => textmap(files(pk3), "MAP01").thing.map((t) => t.type);
  assert.equal(things(pics.buildPk3()).filter((t) => t >= 20520).length, 4);
  assert.deepEqual(things(pics.buildPk3(false)), [1]);
  const names = new Set(pics.SIDES.map((s) => s.name));
  for (const b of Object.values(pics.BOXES.MAP01)) for (const n of b.pair || []) assert.ok(names.has(n), n);
});

test("MAP20 spawns a replaced class both ways, an effect in a plain one's place and a plain actor in an effect's", () => {
  assert.match(fx.DECORATE, /actor ZxFxNewBall : ZxFxOldBall replaces ZxFxOldBall\n\{\n\tFUA_EFFECT/);
  assert.match(fx.DECORATE, /actor ZxFxNewSpark replaces ZxFxOldSpark\n\{\n\t\+NOINTERACTION\n/);
  assert.deepEqual(fx.MAPS.MAP20.refused, ["ZxFxSpawnsUnreplaced"]);
  assert.deepEqual(fx.MAPS.MAP20.stands, ["ZxFxNewSpark"]);
});
