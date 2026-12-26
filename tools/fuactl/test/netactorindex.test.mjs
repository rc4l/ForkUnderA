import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeReads, judgeNetplay, buildNetIndexPk3, setupFaults, playerFaults, ENTER_WORDS, WANT, INDEX, NEWREF, FN, SET_WORDS, CLIENT_WORDS, SETUP_WORDS, DECORATE, STRINGS, FX_CLASS, SETUP_CLASS, SETUP_SCRIPT } from "../scenarios/netactorindex.mjs";

const good = { ia: INDEX.narrow, ib: INDEX.wide, ifx: 1, i3: -1073741825, iset: 0 };

test("a client passes with every read the server's, and each wrong read is named", () => {
  assert.deepEqual(judgeReads("c", good, WANT.set), []);
  assert.deepEqual(judgeReads("c", { ia: INDEX.wide, ib: 0, ifx: 1, i3: 0, iset: 0 }, WANT.moved), []);
  assert.match(judgeReads("c", { ...good, ia: 0 }, WANT.set).join(), /c read ia 0, not 3/);
  assert.match(judgeReads("c", { ...good, ib: 0 }, WANT.set).join(), /read ib 0, not 20000/);
  assert.match(judgeReads("c", { ...good, ifx: 0 }, WANT.set).join(), /read ifx 0, not 1/);
  assert.match(judgeReads("c", { ...good, iset: 1 }, WANT.set).join(), /read iset 1, not 0/);
  assert.match(judgeReads("c", { ...good, i3: 0 }, WANT.set).join(), /holder as 0, not an actor/);
  assert.match(judgeReads("c", { ...good, i3: -7 }, WANT.set).join(), /holder as -7, not an actor/);
  assert.match(judgeReads("c", { ...good, i3: NaN }, WANT.set).join(), /holder as NaN, not an actor/);
  assert.match(judgeReads("c", { ...WANT.moved, i3: -1073741825 }, WANT.moved).join(), /not none/);
});

test("the server indexes a FUA_NEWREF copy and the client asks all three functions", () => {
  assert.ok(SET_WORDS.includes(NEWREF) && SET_WORDS.includes(FN.SetActorIndex));
  // [Doruk-Aksoy] The spawn's class is the copy's own string, pushed four arguments before its new tid.
  assert.equal(STRINGS[SET_WORDS[SET_WORDS.indexOf(NEWREF) - 8]], FX_CLASS);
  for (const fn of Object.values(FN)) assert.ok(CLIENT_WORDS.includes(fn), fn);
  assert.ok(INDEX.wide > 16383 && INDEX.narrow <= 16383);
  assert.ok(DECORATE.includes("+NONETID"));
  const bytes = buildNetIndexPk3().toString("latin1");
  assert.ok(bytes.includes("maps/MAP01.wad") && bytes.includes("user int zx_ia = -7;") && bytes.includes("user int zx_isetup = -7;"));
});

test("each player's body is indexed as it enters and read back by the index that finds it", () => {
  assert.ok(ENTER_WORDS.includes(FN.SetActorIndex) && ENTER_WORDS.includes(INDEX.player));
  assert.deepEqual(playerFaults("c", { ip0: INDEX.player, ip1: INDEX.player + 1 }), []);
  assert.match(playerFaults("c", { ip0: INDEX.player, ip1: 0 }).join(), /c read player 1's body, found by index 102, as index 0/);
});

test("the setup monster is spawned by FUA_NEWREF and indexed, and its ClientSetup asks its own index", () => {
  assert.equal(STRINGS[SET_WORDS[SET_WORDS.lastIndexOf(NEWREF) - 8]], SETUP_CLASS);
  assert.ok(SET_WORDS.includes(INDEX.setup) && SETUP_WORDS.includes(FN.ActorIndex));
  assert.ok(DECORATE.includes(`ClientSetup:\n    TNT1 A 0 A_ClientsideACSExecute("${SETUP_SCRIPT}")`));
  assert.deepEqual(setupFaults("c", INDEX.setup), []);
  assert.match(setupFaults("c", -7).join(), /c's ClientSetup read its index as -7, not 11/);
});

test("the judge asks before and after the late join and after the move, and remakes the player's mirrors", async () => {
  const sent = [], remakes = [];
  const setup = { player: INDEX.setup, late: INDEX.setup, remade: INDEX.setup }, remake = { drops: true };
  const reply = { ia: INDEX.narrow, ib: INDEX.wide, ifx: 1, i3: -5, iset: 0 };
  const bodies = { ip0: INDEX.player, ip1: INDEX.player + 1 };
  const phase = { moved: false };
  const client = (name) => ({ c: { name } });
  const exec = async (c, cmd) => {
    if (c.name === "server") {
      sent.push(cmd); if (cmd === "puke 4") phase.moved = true; return "";
    }
    if (cmd === "zx_isetup -7") { setup[c.name] = -7; return ""; }
    if (cmd === "fua_csnap_remake") {
      remakes.push(c.name);
      if (!remake.drops) return "fua_csnap_remake: no mirrors";
      setup[c.name] = setup.remade;
      return "fua_csnap_remake: 4 mirrors dropped";
    }
    if (cmd === "zx_isetup") return `"zx_isetup" is "${setup[c.name]}"`;
    const k = cmd.slice(3);
    const v = bodies[k] ?? (phase.moved ? { ...WANT.moved, i3: 0 }[k] : reply[k]);
    return `"${cmd}" is "${Number(v)}"`;
  };
  const run = (x = exec) => judgeNetplay(set, "t", {}, { exec: x, waitTics: async () => {}, join: async () => client("late") });
  const set = { server: client("server"), clients: [client("player")] };
  const res = await run();
  assert.equal(res.failed, 0, res.line);
  assert.deepEqual(sent, ["puke 1", "puke 2", "puke 2", "puke 4", "puke 2"]);
  assert.deepEqual(remakes, ["player"]);
  assert.match(res.line, /new and remade mirrors/);
  // [Doruk-Aksoy] A remade mirror whose setup never runs is named, and a remake that drops nothing too.
  phase.moved = false; setup.remade = -7;
  assert.match((await run()).line, /the player's remade mirror's ClientSetup read its index as -7/);
  phase.moved = false; remake.drops = false; setup.player = INDEX.setup;
  assert.match((await run()).line, /the player's fua_csnap_remake dropped nothing \("fua_csnap_remake: no mirrors"\)/);
  remake.drops = true; setup.remade = INDEX.setup;
  setup.player = INDEX.setup;
  phase.moved = false;
  // [Doruk-Aksoy] A client reading another player's body as unindexed is named.
  bodies.ip1 = 0;
  assert.match((await run()).line, /the late joiner read player 1's body, found by index 102, as index 0; the player's client read player 1's/);
  bodies.ip1 = INDEX.player + 1;
  phase.moved = false;
  setup.player = INDEX.setup;
  const bad = await run(async (c, cmd) => (cmd === "puke 4" ? "" : exec(c, cmd)));
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /after the move read ia 3, not 20000/);
});
