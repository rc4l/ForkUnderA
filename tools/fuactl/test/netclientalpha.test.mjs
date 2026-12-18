// [Kaori-Chani] The client alpha scenario: its orb, its scripts, its configs, and the judge against
// a world that keeps a client's own looks and one that writes the server's every frame.
import test from "node:test";
import assert from "node:assert/strict";
import { ORB, ORB_ED, ORB_TID, ORB_SPOT, APROP, OWN, SERVER_ALPHA, ALPHA_SLACK, READS, DECORATE,
  SCRIPTS, CONFIGS, buildOrbMap, buildOrbPk3, looksOf, readFaults, phaseFaults, orbRow,
  judgeNetplay } from "../scenarios/netclientalpha.mjs";
import { PCD, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("the orb is a networked Alpha 0 thing with its TID, north of the starts", () => {
  const things = buildOrbMap().things;
  const orbs = things.filter((t) => t.type === ORB_ED);
  assert.equal(orbs.length, 1);
  assert.deepEqual([orbs[0].x, orbs[0].y, orbs[0].id], [...ORB_SPOT, ORB_TID]);
  assert.ok(DECORATE.includes(`Actor ${ORB} ${ORB_ED}`));
  assert.ok(DECORATE.includes("Alpha 0\n"));
  assert.ok(DECORATE.includes("RenderStyle Translucent"));
  assert.ok(!DECORATE.includes("CLIENTSIDEONLY"));
  assert.ok(buildOrbPk3().toString("latin1").includes("decorate.txt"));
});

test("script 2 is the client's, CLIENTSIDE and NET, and 1 and 3 are the server's", () => {
  const [one, two, three] = SCRIPTS;
  assert.deepEqual(SCRIPTS.map((s) => s.number), [1, 2, 3]);
  assert.equal(two.flags, SCRIPTF.CLIENTSIDE | SCRIPTF.NET);
  assert.equal(one.flags, undefined);
  assert.equal(three.flags, undefined);
  const sets = (code) => code.flatMap((w, i) => ((w === PCD.SETACTORPROPERTY)
    ? [[code[i - 5], code[i - 3], code[i - 1]]] : []));
  const fx = (v) => Math.round(v * 65536);
  assert.deepEqual(sets(one.code), [[ORB_TID, APROP.Alpha, fx(SERVER_ALPHA)]]);
  assert.deepEqual(sets(two.code), [[ORB_TID, APROP.Alpha, fx(OWN.alpha)],
    [ORB_TID, APROP.ScaleX, fx(OWN.sx)]]);
  assert.deepEqual(sets(three.code), [[ORB_TID, APROP.Gravity, fx(0.5)]]);
  assert.deepEqual(two.code.slice(-7), [PCD.PUSHNUMBER, ORB_TID, PCD.PUSHNUMBER, -1,
    PCD.LSPEC1 + 1, SPECIAL.Thing_SetTranslation, PCD.TERMINATE]);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});

test("orbRow takes the mirror where one is listed, else the copy, else none", () => {
  const copy = { c: ORB, netid: 5 }, mirror = { c: ORB, netid: 5, mirror: 1 };
  assert.equal(orbRow([copy, mirror, { c: "DoomPlayer" }]), mirror);
  assert.equal(orbRow([{ c: "DoomPlayer" }, copy]), copy);
  assert.equal(orbRow([]), null);
  assert.equal(orbRow(null), null);
  assert.deepEqual(looksOf({ c: ORB, alpha: 1, sx: 2, tr: 7, x: 3 }), { alpha: 1, sx: 2, tr: 7 });
  assert.equal(looksOf(null), null);
});

test("readFaults names each look off what is wanted, alpha within its slack", () => {
  const want = { alpha: 1, sx: 2, tr: "own" };
  assert.deepEqual(readFaults({ alpha: 1 - ALPHA_SLACK, sx: 2, tr: 7 }, want, 7), []);
  assert.deepEqual(readFaults({ alpha: 0, sx: 1, tr: 0 }, want, 7),
    ["alpha 0.000, not 1", "scale 1.000, not 2", "translation 0, not its own"]);
  assert.deepEqual(readFaults({ alpha: 1, sx: 2, tr: 8 }, want, 7), ["translation 8, not its own"]);
  assert.deepEqual(readFaults({ alpha: 1, sx: 2, tr: 8 }, want, undefined), []);
  assert.deepEqual(readFaults({ alpha: 0, sx: 1, tr: 3 }, { alpha: 0, sx: 1, tr: 0 }),
    ["translation 3, not 0"]);
  assert.deepEqual(readFaults(null, want, 7), ["no orb"]);
});

test("phaseFaults gives each fault once, with the reads it came in", () => {
  const want = { alpha: 1, sx: 2, tr: "own" };
  const ok = { alpha: 1, sx: 2, tr: 7 };
  assert.deepEqual(phaseFaults("p", [ok, { ...ok, alpha: 0 }, null, { ...ok, alpha: 0 }], want, 7),
    ["p: alpha 0.000, not 1 in reads 1,3 of 4", "p: no orb in reads 2 of 4"]);
  assert.deepEqual(phaseFaults("p", [ok, ok], want, 7), []);
});

// [Kaori-Chani] A fake netgame whose `everyFrame` writes the server's alpha and translation each
// read, as f930ba8f's mirror did, and whose `gravityResets` puts a props set's class scale back.
function fakeWorld({ everyFrame = false, gravityResets = false } = {}) {
  const server = { role: "server", c: { name: "server" } };
  const player = { role: "player", c: { name: "player" } };
  const observer = { role: "observer", c: { name: "observer" } };
  const told = { alpha: 0, sx: 1, tr: 0 };
  const drawn = new Map([[player, { ...told }], [observer, { ...told }]]);
  const set = { server, clients: [player, observer] };
  const byC = new Map([[server.c, server], [player.c, player], [observer.c, observer]]);
  const log = [];
  const exec = async (c, cmd) => {
    log.push(`${byC.get(c).role} ${cmd}`);
    if (cmd === "puke 2") Object.assign(drawn.get(byC.get(c)), { alpha: 1, sx: 2, tr: 65536 });
    if (cmd === "puke 3" && gravityResets) for (const d of drawn.values()) d.sx = 1;
    if (cmd === "puke 1") {
      told.alpha = SERVER_ALPHA;
      for (const d of drawn.values()) d.alpha = SERVER_ALPHA;
    }
  };
  const rows = async (m) => {
    if (m === server) return [{ c: ORB, ...told }];
    const d = drawn.get(m);
    if (everyFrame) Object.assign(d, { alpha: told.alpha, tr: told.tr });
    return [{ c: "DoomPlayer" }, { c: ORB, mirror: 1, ...d }];
  };
  return { set, deps: { exec, rows, waitTics: async () => {} }, log };
}

test("a world keeping the client's own looks until the server's next change passes", async () => {
  const w = fakeWorld();
  const r = await judgeNetplay(w.set, "netclientalpha snap3", {}, w.deps);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS netclientalpha snap3: the player's client draws its own alpha/);
  assert.deepEqual(w.log, ["player puke 2", "server puke 3", "server puke 1"]);
});

test("a mirror that writes the server's alpha every frame fails, as f930ba8f's did", async () => {
  const w = fakeWorld({ everyFrame: true });
  const r = await judgeNetplay(w.set, "netclientalpha snap3", {}, w.deps);
  assert.equal(r.failed, 1);
  assert.ok(r.line.includes(`the player's client: its own looks: alpha 0.000, not 1 in reads `
    + `0,1,2,3,4,5,6,7,8,9 of ${READS.own}`), r.line);
  assert.ok(r.line.includes("the player's client: its own looks: translation 0, not its own"));
  assert.ok(!r.line.includes("the observer's client"), r.line);
});

test("a props set that puts the class's scale back fails after the gravity", async () => {
  const w = fakeWorld({ gravityResets: true });
  const r = await judgeNetplay(w.set, "x", {}, w.deps);
  assert.ok(r.line.includes("the player's client: after the gravity: scale 1.000, not 2"), r.line);
  assert.ok(r.line.includes("the player's client: after the server's alpha: scale 1.000, not 2"));
});

test("a client with no orb is a fault in every phase, never a pass", async () => {
  const w = fakeWorld();
  w.set.clients[1] = { ...w.set.clients[1] };
  const r = await judgeNetplay(w.set, "x", {}, { ...w.deps,
    rows: async (m) => ((m === w.set.clients[1]) ? [] : w.deps.rows(m)) });
  assert.equal(r.failed, 1);
  assert.ok(r.line.includes("the observer's client: before: no orb in reads 0 of 1"), r.line);
  assert.ok(r.line.includes("the observer's client: after the server's alpha: no orb"), r.line);
});

test("a server whose orb is not at the told alpha is a fault", async () => {
  const w = fakeWorld();
  const r = await judgeNetplay(w.set, "x", {}, { ...w.deps,
    rows: async (m) => ((m === w.set.server) ? [] : w.deps.rows(m)) });
  assert.ok(r.line.includes(`the server: alpha no orb, not ${SERVER_ALPHA}`), r.line);
});
