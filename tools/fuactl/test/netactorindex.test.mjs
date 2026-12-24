import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeReads, judgeNetplay, buildNetIndexPk3, setupFaults, WANT, INDEX, NEWREF, FN, SET_WORDS, CLIENT_WORDS, SETUP_WORDS, DECORATE, STRINGS, FX_CLASS, SETUP_CLASS, SETUP_SCRIPT } from "../scenarios/netactorindex.mjs";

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

test("the setup monster is spawned by FUA_NEWREF and indexed, and its ClientSetup asks its own index", () => {
  assert.equal(STRINGS[SET_WORDS[SET_WORDS.lastIndexOf(NEWREF) - 8]], SETUP_CLASS);
  assert.ok(SET_WORDS.includes(INDEX.setup) && SETUP_WORDS.includes(FN.ActorIndex));
  assert.ok(DECORATE.includes(`ClientSetup:\n    TNT1 A 0 A_ClientsideACSExecute("${SETUP_SCRIPT}")`));
  assert.deepEqual(setupFaults("c", 3, INDEX.setup), []);
  assert.deepEqual(setupFaults("c", 2, -7), []);
  assert.match(setupFaults("c", 3, -7).join(), /c's ClientSetup read its index as -7, not 11/);
});

test("the judge asks before and after the late join and after the move, and remakes the player's mirrors at level 3", async () => {
  const sent = [], drops = [];
  const level = { n: 3 }, setup = { player: INDEX.setup, late: INDEX.setup, remade: INDEX.setup }, remake = { on: false, asked: 0 };
  const reply = { ia: INDEX.narrow, ib: INDEX.wide, ifx: 1, i3: -5, iset: 0 };
  const phase = { moved: false };
  const client = (name) => ({ c: { name } });
  const exec = async (c, cmd) => {
    if (c.name === "server") {
      if (cmd === "fua_snap_nolegacy") return `"fua_snap_nolegacy" is "${level.n}"`;
      sent.push(cmd); if (cmd === "puke 4") phase.moved = true; return "";
    }
    if (cmd === "zx_isetup -7") { setup[c.name] = -7; return ""; }
    if (cmd === "fua_csnap_remake") { remake.asked++; if (!remake.on) return "Unknown command \"fua_csnap_remake\""; setup[c.name] = setup.remade; return "fua_csnap_remake: 4 mirrors dropped"; }
    if (cmd.startsWith("fua_net_fakeloss 100")) { drops.push(cmd); setup[c.name] = setup.remade; return ""; }
    if (cmd.startsWith("fua_net_fakeloss")) return "";
    if (cmd === "zx_isetup") return `"zx_isetup" is "${setup[c.name]}"`;
    const k = cmd.slice(3);
    const v = phase.moved ? { ...WANT.moved, i3: 0 }[k] : reply[k];
    return `"${cmd}" is "${Number(v)}"`;
  };
  const set = { server: client("server"), clients: [client("player")] };
  const res = await judgeNetplay(set, "t", {}, { exec, waitTics: async () => {}, join: async () => client("late") });
  assert.equal(res.failed, 0, res.line);
  assert.deepEqual(sent, ["puke 1", "puke 2", "puke 2", "puke 4", "puke 2"]);
  assert.deepEqual(drops, ["fua_net_fakeloss 100; fua_csnap_ghosts 0"]);
  assert.match(res.line, /new and remade mirrors/);
  // [Doruk-Aksoy] A remade mirror whose setup never runs is retried, then named.
  phase.moved = false; setup.remade = -7;
  const never = await judgeNetplay(set, "t", {}, { exec, waitTics: async () => {}, join: async () => client("late") });
  assert.equal(drops.length, 6);
  assert.match(never.line, /the player's remade mirror's ClientSetup read its index as -7/);
  // [Doruk-Aksoy] At level 2 nothing is dropped and no setup read is judged.
  phase.moved = false; level.n = 2; setup.late = -7; drops.length = 0;
  const two = await judgeNetplay(set, "t", {}, { exec, waitTics: async () => {}, join: async () => client("late") });
  assert.equal(two.failed, 0, two.line);
  assert.deepEqual(drops, []);
  level.n = 3; setup.late = INDEX.setup; setup.remade = INDEX.setup;
  // [Doruk-Aksoy] An engine with fua_csnap_remake (#801) drops the mirrors with it, and nothing goes through the held-packet fallback.
  phase.moved = false; remake.on = true; remake.asked = 0; setup.player = INDEX.setup;
  const once = await judgeNetplay(set, "t", {}, { exec, waitTics: async () => {}, join: async () => client("late") });
  assert.equal(once.failed, 0, once.line);
  assert.equal(remake.asked, 1);
  assert.deepEqual(drops, []);
  remake.on = false;
  phase.moved = false;
  const bad = await judgeNetplay(set, "t", {}, { exec: async (c, cmd) => (cmd === "puke 4" ? "" : exec(c, cmd)), waitTics: async () => {}, join: async () => client("late") });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /after the move read ia 3, not 20000/);
});
