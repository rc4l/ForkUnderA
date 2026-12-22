import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeReads, judgeNetplay, buildNetIndexPk3, WANT, INDEX, NEWREF, FN, SET_WORDS, CLIENT_WORDS, DECORATE, STRINGS, FX_CLASS } from "../scenarios/netactorindex.mjs";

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
  assert.ok(bytes.includes("maps/MAP01.wad") && bytes.includes("user int zx_ia = -7;"));
});

test("the judge asks before and after the late join and after the move", async () => {
  const sent = [];
  const reply = { ia: INDEX.narrow, ib: INDEX.wide, ifx: 1, i3: -5, iset: 0 };
  const phase = { moved: false };
  const client = (name) => ({ c: { name } });
  const exec = async (c, cmd) => {
    if (c.name === "server") { sent.push(cmd); if (cmd === "puke 4") phase.moved = true; return ""; }
    const k = cmd.slice(3);
    const v = phase.moved ? { ...WANT.moved, i3: 0 }[k] : reply[k];
    return `"${cmd}" is "${Number(v)}"`;
  };
  const set = { server: client("server"), clients: [client("player")] };
  const res = await judgeNetplay(set, "t", {}, { exec, waitTics: async () => {}, join: async () => client("late") });
  assert.equal(res.failed, 0, res.line);
  assert.deepEqual(sent, ["puke 1", "puke 2", "puke 2", "puke 4", "puke 2"]);
  phase.moved = false;
  const bad = await judgeNetplay(set, "t", {}, { exec: async (c, cmd) => (cmd === "puke 4" ? "" : exec(c, cmd)), waitTics: async () => {}, join: async () => client("late") });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /after the move read ia 3, not 20000/);
});
