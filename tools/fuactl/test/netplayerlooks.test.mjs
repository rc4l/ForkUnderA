// [Kaori-Chani] The player looks scenario: its scripts, its configs, and the judge against a world
// that shows a client's own looks on another player and ones that lose them or keep them too long.
import test from "node:test";
import assert from "node:assert/strict";
import { APROP, TRANSLUCENT, OWN, SERVER_ALPHA, ALPHA_SLACK, PLAYER, READS, SCRIPTS, CONFIGS,
  buildLooksMap, buildLooksPk3, playerRow, looksOf, readFaults, phaseFaults, judgeNetplay }
  from "../scenarios/netplayerlooks.mjs";
import { ACSF, PCD, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const FULL = { alpha: 1, style: 1, sx: 1, sy: 1, tr: 65536 };

test("each script acts on the player, script 2 the client's and 1 and 3 the server's", () => {
  const [one, two, three] = SCRIPTS;
  assert.deepEqual(SCRIPTS.map((s) => s.number), [1, 2, 3]);
  assert.equal(two.flags, SCRIPTF.CLIENTSIDE | SCRIPTF.NET);
  assert.deepEqual([one.flags, three.flags], [undefined, undefined]);
  assert.equal(ACSF.SetActivatorToPlayer, 131);
  for (const s of SCRIPTS) {
    assert.deepEqual(s.code.slice(0, 6), [PCD.PUSHNUMBER, PLAYER, PCD.CALLFUNC, 1,
      ACSF.SetActivatorToPlayer, PCD.DROP]);
    assert.equal(s.code.at(-1), PCD.TERMINATE);
  }
  const sets = (code) => code.flatMap((w, i) => ((w === PCD.SETACTORPROPERTY)
    ? [[code[i - 5], code[i - 3], code[i - 1]]] : []));
  const fx = (v) => Math.round(v * 65536);
  assert.deepEqual(sets(one.code), [[0, APROP.Alpha, fx(SERVER_ALPHA)]]);
  assert.deepEqual(sets(two.code), [[0, APROP.RenderStyle, TRANSLUCENT],
    [0, APROP.Alpha, fx(OWN.alpha)], [0, APROP.ScaleX, fx(OWN.sx)],
    [0, APROP.ScaleY, fx(OWN.sy)]]);
  assert.deepEqual(sets(three.code), [[0, APROP.Gravity, fx(0.5)]]);
  assert.deepEqual(two.code.slice(-7), [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1,
    PCD.LSPEC1 + 1, SPECIAL.Thing_SetTranslation, PCD.TERMINATE]);
});

test("the map has the players' starts, and the configs are legacy's and level 3's", () => {
  assert.deepEqual(buildLooksMap().things.map((t) => t.type), [1, 2, 3, 4]);
  assert.ok(buildLooksPk3().length > 0);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy]),
    [["legacy", 0], ["snap3", 3]]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});

test("playerRow takes the mirror at level 3 and the pawn below it, never the other", () => {
  const pawn = { player: PLAYER, ...FULL }, mirror = { player: PLAYER, mirror: true, ...FULL };
  assert.equal(playerRow([pawn, mirror, { player: 1 }], true), mirror);
  assert.equal(playerRow([mirror, pawn], false), pawn);
  assert.equal(playerRow([pawn], true), null);
  assert.equal(playerRow(null, false), null);
  assert.deepEqual(looksOf({ ...FULL, x: 3 }), FULL);
  assert.equal(looksOf(null), null);
});

test("readFaults names each look off what is wanted, and one still the server's", () => {
  assert.deepEqual(readFaults({ ...FULL, alpha: 1 - ALPHA_SLACK }, FULL), []);
  assert.deepEqual(readFaults({ ...FULL, alpha: 0.5, sy: 2, tr: 0 }, FULL),
    ["alpha 0.5, not 1", "sy 2, not 1", "tr 0, not 65536"]);
  assert.deepEqual(readFaults(FULL, { ...FULL, not: ["style", "tr"] }),
    ["style 1, still the server's", "tr 65536, still the server's"]);
  assert.deepEqual(readFaults(null, FULL), ["no player"]);
  assert.deepEqual(phaseFaults("p", [FULL, { ...FULL, sx: 2 }, null, { ...FULL, sx: 2 }], FULL),
    ["p: sx 2, not 1 in reads 1,3 of 4", "p: no player in reads 2 of 4"]);
});

// [Kaori-Chani] A fake netgame whose observer draws the player from `drawn`: `deaf` never takes
// the script's looks, `forgets` loses them on a remake and `sticks` keeps them on the next body.
function fakeWorld({ level3 = true, deaf = false, forgets = false, sticks = false,
  undying = false } = {}) {
  const server = { role: "server", c: { name: "server" } };
  const player = { role: "player", c: { name: "player" } };
  const observer = { role: "observer", c: { name: "observer" } };
  const byC = new Map([server, player, observer].map((m) => [m.c, m]));
  let told = { ...FULL }, drawn = { ...FULL }, health = 100;
  const log = [];
  const exec = async (c, cmd) => {
    log.push(`${byC.get(c).role} ${cmd}`);
    if (cmd === "puke 2" && !deaf) Object.assign(drawn, OWN, { style: 64, tr: 131072 });
    if (cmd === "puke 1") told.alpha = drawn.alpha = SERVER_ALPHA;
    if (cmd === "kill" && !undying) health = 0;
    if (cmd === "+use" && health <= 0) {
      health = 100;
      told = { ...FULL };
      if (!sticks) drawn = { ...FULL };
    }
    if (cmd !== "fua_csnap_remake") return "";
    if (forgets) drawn = { ...told };
    return "fua_csnap_remake: 2 mirrors dropped, made again at the next ghost frame\n";
  };
  const rows = async (m) => {
    if (m === server) return [{ player: PLAYER, health, ...told }];
    const row = { player: PLAYER, health, ...drawn };
    return level3 ? [{ player: PLAYER, health, ...FULL }, { ...row, mirror: true }] : [row];
  };
  return { set: { server, clients: [player, observer] }, log,
    opts: { config: CONFIGS[level3 ? 1 : 0] }, deps: { exec, rows, waitTics: async () => {} } };
}
const judge = (w) => judgeNetplay(w.set, "x", w.opts, w.deps);

test("a client drawing its own looks till the server's next and the next body passes", async () => {
  const at3 = fakeWorld(), legacy = fakeWorld({ level3: false });
  for (const w of [at3, legacy]) {
    const r = await judge(w);
    assert.equal(r.failed, 0, r.line);
  }
  const start = ["observer puke 2"], end = ["server puke 3", "server puke 1", "player kill",
    "player +use", "player -use"];
  assert.deepEqual(at3.log, [...start, "observer fua_csnap_remake", ...end]);
  assert.deepEqual(legacy.log, [...start, ...end], "nothing to remake on legacy");
});

test("a mirror the script never reaches fails from its first phase", async () => {
  const r = await judge(fakeWorld({ deaf: true }));
  assert.equal(r.failed, 1);
  const all = [...Array(READS).keys()].join(",");
  for (const f of ["alpha 1, not 0.25", "sx 1, not 2", "sy 1, not 1.5",
    "style 1, still the server's", "tr 65536, still the server's"])
    assert.ok(r.line.includes(`its own looks: ${f} in reads ${all} of ${READS}`), r.line);
  assert.ok(!r.line.includes("on their next body"), r.line);
});

test("looks lost on a remake, or kept on the next body, fail in that phase", async () => {
  const lost = await judge(fakeWorld({ forgets: true }));
  assert.ok(lost.line.includes("on a mirror made again: alpha 1, not 0.25"), lost.line);
  assert.ok(!lost.line.includes("its own looks:"), lost.line);
  const kept = await judge(fakeWorld({ sticks: true }));
  assert.ok(kept.line.includes("on their next body: alpha 0.75, not 1"), kept.line);
  assert.ok(!kept.line.includes("after the server's alpha"), kept.line);
});

test("no player drawn, or one who never dies, is a fault and never a pass", async () => {
  const w = fakeWorld();
  const none = await judgeNetplay(w.set, "x", w.opts, { ...w.deps, rows: async () => [] });
  assert.match(none.line, /^FAIL x: the observer's client draws no player before the script$/);
  const r = await judge(fakeWorld({ undying: true }));
  assert.match(r.line, /the player had no new body within 350 tics/);
});
