import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeReads, judgeNetplay, buildNetExecRefsPk3, WANT, FN, SERVER, CLIENT, SCRIPTS, STRINGS, MASK, MARK, SERVER_ONLY, NEWREF, DECORATE, COS, BODY_INDEX } from "../scenarios/netexecrefs.mjs";

// [Doruk-Aksoy] Every read as it should be, the corpse read as the corpse.
const GOOD = { ...WANT.take, ...WANT.body, d1: 1, d2: 0, k1: 1, ...WANT.stale, ...WANT.server, ...WANT.serverStale, ...WANT.expire, ...WANT.expireNone, ...WANT.fresh, ...WANT.routed, ...WANT.watched };

test("a read passes when it is the one wanted or one of those allowed, and each wrong one is named", () => {
  assert.deepEqual(judgeReads("c", GOOD, WANT.take), []);
  assert.deepEqual(judgeReads("c", { d1: 0, d2: 0, k1: 0 }, WANT.corpse), []);
  assert.match(judgeReads("c", { ...GOOD, e1: 0 }, WANT.take).join(), /c read e1 0, not 1/);
  assert.match(judgeReads("c", { ...GOOD, e4: 0 }, WANT.take).join(), /read e4 0, not 42/);
  assert.match(judgeReads("c", { ...GOOD, d1: 3 }, WANT.corpse).join(), /read d1 3, not 0 or 1/);
  assert.match(judgeReads("c", { ...GOOD, k1: 3 }, WANT.corpse).join(), /read k1 3, not 0 or 1/);
  assert.match(judgeReads("c", { ...GOOD, d2: -1073741825 }, WANT.corpse).join(), /read d2 -1073741825, not 0/);
  assert.match(judgeReads("c", { ...GOOD, e2: NaN }, WANT.take).join(), /read e2 NaN, not 0/);
});

test("the server sends refs by mask and the clients ask both lookups", () => {
  assert.ok(SERVER.setup.includes(NEWREF) && SERVER.setup.includes(FN.RefNetID));
  for (const k of ["send", "body", "after", "stale", "expire", "expirenone", "fresh"]) assert.ok(SERVER[k].includes(FN.NamedExecuteRefs), k);
  // [Doruk-Aksoy] The expiring marks are removed in the tic they are sent, the fresh one kept, and only the first expiry has an activator.
  for (const k of ["expire", "expirenone"]) assert.ok(SERVER[k].includes(NEWREF) && SERVER[k].includes(132), k);
  assert.ok(SERVER.fresh.includes(NEWREF) && !SERVER.fresh.includes(132));
  assert.ok(SERVER.expire.includes(FN.SetActivator) && !SERVER.expirenone.includes(FN.SetActivator));
  assert.ok(SERVER.send.includes(MASK.take) && SERVER.stale.includes(MASK.stale));
  for (const fn of [FN.RefNetID, FN.NetIDRef]) assert.ok(CLIENT.zx_take.includes(fn), fn);
  // [Doruk-Aksoy] Every script fua_NamedExecuteRefs names is a clientside script of the map.
  for (const name of ["zx_take", "zx_body", "zx_corpse", "zx_stale", "zx_expire", "zx_expirenone", "zx_fresh"]) assert.ok(CLIENT[name] && STRINGS.includes(name), name);
  assert.ok(STRINGS.includes(MARK) && STRINGS.includes(SERVER_ONLY));
  assert.ok(DECORATE.includes("+SERVERSIDEONLY") && DECORATE.includes(`actor ${COS}\n{\n  +NONETID`));
  // [Doruk-Aksoy] The routed effect is spawned by FUA_NEWREF and sent with its net ref in the same script, so in its spawn tic; the watched body gets its index.
  assert.ok(SERVER.routed.includes(NEWREF) && SERVER.routed.includes(FN.RefNetID) && SERVER.routed.includes(FN.NamedExecuteRefs));
  assert.ok(SERVER.indexbody.includes(FN.SetActorIndex) && SERVER.indexbody.includes(BODY_INDEX));
  assert.ok(CLIENT.zx_routed.includes(FN.NetIDRef) && CLIENT.zx_watched.includes(FN.ActorByIndex));
  const bytes = buildNetExecRefsPk3().toString("latin1");
  assert.ok(bytes.includes("maps/MAP01.wad") && bytes.includes("user int zx_e1 = -7;") && bytes.includes("server int zx_v1 = -7;"));
});

test("the judge reads before and after the respawn, the expiries, the late join, the removal and a spectator", async () => {
  const sent = [];
  const client = (name) => ({ c: { name } });
  const reads = (over = {}) => async (c, cmd) => {
    if (cmd === "fua_snap_nolegacy") return `"${cmd}" is "${over.level ?? 3}"`;
    if (cmd.startsWith("puke") || ["kill", "+use", "-use", "spectate", "spynext"].includes(cmd)) { sent.push(`${c.name}: ${cmd}`); return ""; }
    return `"${cmd}" is "${Number({ ...GOOD, ...over }[cmd.slice(3)])}"`;
  };
  const set = { server: client("server"), clients: [client("player")] };
  const deps = (exec) => ({ exec, waitTics: async () => {}, waitInLevel: async () => {},
    join: async (_set, { role }, d) => { if (d?.waitInLevel) await d.waitInLevel({ name: role }, 1); return client(role); } });
  const res = await judgeNetplay(set, "t", {}, deps(reads()));
  assert.equal(res.failed, 0, res.line);
  const p = (k) => `server: puke ${SCRIPTS[k]}`;
  assert.deepEqual(sent, [p("setup"), p("send"), p("body"), "player: kill", "player: +use", "player: -use", p("after"), p("fresh"), p("routed"), p("indexbody"), p("watched"), p("expire"), p("expirenone"),
    p("send"), p("send"), p("body"), p("send"), p("remove"), p("stale"), "spectator: spectate", "spectator: spynext", p("body"), p("watched")]);
  const bad = await judgeNetplay(set, "t", {}, deps(reads({ d1: 3, v3: 5, x1: -7, y2: 0, f1: 0, r1: 0, r2: 0, w1: 0 })));
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /the server read v3 5, not 0/);
  assert.match(bad.line, /after the respawn read d1 3, not 0 or 1/);
  assert.match(bad.line, /a ref that never arrives read x1 -7, not 0/);
  assert.match(bad.line, /with no activator read y2 0, not 1/);
  assert.match(bad.line, /a new actor with no activator read f1 0, not 1/);
  assert.match(bad.line, /a routed effect in its spawn tic read r1 0, not 1; .*read r2 0, not 1/);
  assert.match(bad.line, /its own body's index read w1 0, not 1/);
  assert.match(bad.line, /a still, indexed player read w1 0, not 1/);
  // [Doruk-Aksoy] Below level 3 a ref the legacy spawn let through passes, and a stray value still fails.
  assert.equal((await judgeNetplay(set, "t", {}, deps(reads({ level: 2, x1: 1, y1: 1, r1: 0, r2: 0 })))).failed, 0);
  assert.match((await judgeNetplay(set, "t", {}, deps(reads({ level: 2, r1: 2 })))).line, /spawn tic read r1 2, not 0 or 1/);
  assert.match((await judgeNetplay(set, "t", {}, deps(reads({ level: 3, x1: 1 })))).line, /never arrives read x1 1, not 0/);
  assert.match((await judgeNetplay(set, "t", {}, deps(reads({ level: 2, x1: 2 })))).line, /never arrives read x1 2, not 0 or 1/);
});
