import { test } from "node:test";
import assert from "node:assert/strict";
import { sampleAt, angleApart, diffActors, diffMap, diffLines, readPaged, readWorld, recordServerHistory, netdiff, clientAgreement, diffPlayers, diffLevel, diffScriptFields, seesField, DEFAULT_TOLERANCE } from "../src/netdiff.mjs";

const actor = (netid, extra = {}) => ({ netid, c: "DoomImp", x: 0, y: 0, z: 0, angle: 90, health: 60, player: -1, ...extra });
const sector = (i, extra = {}) => ({ i, floor: 0, ceiling: 128, light: 160, color: 16777215, fade: 0, desat: 0, floorTex: "F", ceilingTex: "C", ...extra });

test("the history sample for a tic is the latest not after it, or the earliest", () => {
  const h = [{ tic: 10 }, { tic: 12 }, { tic: 15 }];
  assert.equal(sampleAt(h, 13).tic, 12);
  assert.equal(sampleAt(h, 15).tic, 15);
  assert.equal(sampleAt(h, 99).tic, 15);
  assert.equal(sampleAt(h, 5).tic, 10);
  assert.equal(sampleAt([], 5), null);
});

test("angles are compared the short way round", () => {
  assert.equal(angleApart(359, 1), 2);
  assert.equal(angleApart(90, 270), 180);
  assert.equal(angleApart(10, 30), 20);
});

test("actors agree within tolerance and every kind of difference is named", () => {
  assert.deepEqual(diffActors([actor(1)], [actor(1, { x: 0.5, angle: 91 })]), []);
  const d = diffActors([actor(1), actor(2), actor(3, { health: 60 }), actor(4)], [actor(1, { x: 5 }), actor(3, { health: 20, c: "Zombie" }), actor(4, { angle: 180 }), actor(9)]);
  const what = d.map((x) => x.what);
  assert.ok(what.includes("DoomImp 2 only on the server"));
  assert.ok(what.includes("DoomImp 9 only on the client"));
  assert.ok(what.includes("DoomImp 1 5.00 units apart"));
  assert.ok(what.includes("class DoomImp on the server, Zombie on the client (3)"));
  assert.ok(what.includes("DoomImp 3 health 60 on the server, 20 on the client"));
  assert.ok(what.includes("DoomImp 4 facing 90 on the server, 180 on the client"));
  assert.deepEqual(diffActors([actor(5, { health: -4 })], [actor(5, { health: -4, x: 9 })]).map((x) => x.what), ["DoomImp 5 (dead) 9.00 units apart"]);
});

// [Doruk-Aksoy] Seen in netmonsterstairs: a telefragged player's -999900 read -32768 on the clients (16-bit player health) and 0 on a late joiner.
test("an actor dead on both sides agrees whatever its health, and dead on one side only does not", () => {
  const player = (health) => actor(2, { c: "DoomPlayer", player: 1, health });
  assert.deepEqual(diffActors([player(-999900)], [player(-32768)]), []);
  assert.deepEqual(diffActors([player(-999900)], [player(0)]), []);
  assert.deepEqual(diffActors([player(-999900)], [player(100)]).map((x) => x.what), ["DoomPlayer 2 (dead) health -999900 on the server, 100 on the client"]);
  assert.deepEqual(diffActors([player(40)], [player(0)]).map((x) => x.what), ["DoomPlayer 2 health 40 on the server, 0 on the client"]);
});

test("a skipped actor and positions switched off compare only presence, class and health", () => {
  assert.deepEqual(diffActors([actor(1)], [actor(1, { x: 50 })], { skip: new Set([1]) }), []);
  assert.deepEqual(diffActors([actor(1)], [actor(1, { x: 50 })], { positions: false }), []);
  assert.equal(diffActors([actor(1)], [actor(1, { health: 59 })], { tolerance: { ...DEFAULT_TOLERANCE, health: 1 } }).length, 0);
});

test("sectors and sidedefs differ field by field", () => {
  const server = { sectors: [sector(0), sector(1)], sides: [{ i: 0, top: "A", mid: "-", bottom: "B", light: 0 }] };
  assert.deepEqual(diffMap(server, server), []);
  const client = { sectors: [sector(0, { floor: 0.2 }), sector(1, { ceiling: 64, light: 200, floorTex: "X" })], sides: [{ i: 0, top: "A", mid: "-", bottom: "SW2", light: 0 }] };
  const d = diffMap(server, client).map((x) => x.what);
  assert.deepEqual(d, ["sector 1: ceiling 128/64, light 160/200, floorTex F/X (server/client)", "side 0: bottom B/SW2 (server/client)"]);
  assert.match(diffMap(server, { sectors: [sector(0)], sides: [] })[0].what, /2 sectors on the server, 1 on the client/);

  // [rc4l] What only a server writes: a sector's gravity, special, reflection, scale and rotation, a side's flags and a line's alpha and flags.
  const more = { sectors: [sector(0, { gravity: 1, special: 0, reflect: [0, 0], scale: [1, 1, 1, 1], rotation: [0, 0] })], sides: [{ i: 0, top: "A", flags: 0 }], lines: [{ i: 0, alpha: 1, flags: 0 }] };
  const changed = { sectors: [sector(0, { gravity: 0.5, special: 1024, reflect: [0.25, 0], scale: [2, 1, 1, 1], rotation: [90, 0] })], sides: [{ i: 0, top: "A", flags: 4 }], lines: [{ i: 0, alpha: 0.5, flags: 2 }] };
  assert.deepEqual(diffMap(more, changed).map((x) => x.what), ["sector 0: gravity 1/0.5, special 0/1024, reflect 0,0/0.25,0, scale 1,1,1,1/2,1,1,1, rotation 0,0/90,0 (server/client)",
    "side 0: flags 0/4 (server/client)", "line 0: alpha 1/0.5, flags 0/2 (server/client)"]);
  assert.deepEqual(diffMap(more, { ...changed, lines: undefined, sides: [], sectors: more.sectors }), []);
});

test("a 3D floor's light list differs by its heights or its length, within the height tolerance", () => {
  const lit = (lights) => ({ sectors: [sector(0, { lights })], sides: [] });
  assert.deepEqual(diffMap(lit([192, 64]), lit([192, 64.0005])), []);
  assert.deepEqual(diffMap(lit([192, 64]), lit([256, 64])).map((x) => x.what), ["sector 0: lights 192,64/256,64 (server/client)"]);
  assert.deepEqual(diffMap(lit([192, 64]), lit([192])).map((x) => x.what), ["sector 0: lights 192,64/192 (server/client)"]);
  assert.deepEqual(diffMap(lit(undefined), lit([])), [], "a row from an old binary lists none");
});

test("the verdict lines agree or list each difference", () => {
  assert.deepEqual(diffLines("MAP01", [], { actors: 3, sectors: 9, sides: 30 }), ["AGREE MAP01: 3 actors, 9 sectors, 30 sides"]);
  assert.deepEqual(diffLines("MAP01", [], { actors: 3, sectors: 9, sides: 30, lines: 20 }), ["AGREE MAP01: 3 actors, 9 sectors, 30 sides, 20 lines"]);
  const many = Array.from({ length: 45 }, (_, i) => ({ what: `d${i}` }));
  const lines = diffLines("MAP01", many, {});
  assert.equal(lines[0], "DIFFER MAP01: 45 difference(s)");
  assert.equal(lines.length, 42);
  assert.equal(lines.at(-1), "  ... 5 more");
});

test("a paged read takes every page", async () => {
  const calls = [];
  const c = { rpc: async (m, a) => { calls.push(a.first); return { total: 5, sectors: Array.from({ length: Math.min(2, 5 - a.first) }, (_, k) => ({ i: a.first + k })) }; } };
  const rows = await readPaged(c, "world.sectorstate", "sectors", { page: 2 });
  assert.deepEqual(rows.map((r) => r.i), [0, 1, 2, 3, 4]);
  assert.deepEqual(calls, [0, 2, 4]);
  assert.deepEqual(await readPaged({ rpc: async () => null }, "world.sectorstate", "sectors"), []);
});

test("a world read gathers net state, actors, sectors and sides", async () => {
  const c = { rpc: async (m) => ({ "net.state": { gametic: 7 }, "world.actors": { tic: 8, actors: [actor(1)] }, "world.sectorstate": { total: 1, sectors: [sector(0)] }, "world.sidestate": { total: 0, sides: [] } })[m] };
  const w = await readWorld(c);
  assert.equal(w.tic, 8);
  assert.equal(w.actors.length, 1);
  assert.equal(w.sectors.length, 1);
  assert.deepEqual((await readWorld(c, { sides: false })).sides, []);
});

test("the server's history keeps one sample a tic", async () => {
  let t = 0, tic = 10;
  const sc = { rpc: async () => ({ tic: Math.floor(tic++ / 2), actors: [] }) };
  const h = await recordServerHistory(sc, { seconds: 0.01, sleep: async () => {}, now: () => (t += 1) });
  assert.deepEqual(h.map((s) => s.tic), [5, 6, 7, 8, 9]);
});

test("netdiff sets the client's actors against the server at its heard tic and leaves its own pawn out", async () => {
  const history = [{ tic: 100, actors: [actor(1, { x: 0 }), actor(5, { c: "DoomPlayer", player: 1 })] }, { tic: 101, actors: [actor(1, { x: 8 }), actor(5, { c: "DoomPlayer", player: 1 })] }];
  const server = { tic: 102, net: { role: "server" }, actors: [actor(1, { x: 16 })], sectors: [sector(0)], sides: [] };
  const client = { tic: 99, net: { serverTic: 100, consoleplayer: 1 }, actors: [actor(1, { x: 0 }), actor(5, { c: "DoomPlayer", player: 1, x: 30 })], sectors: [sector(0)], sides: [] };
  const reads = [server, client];
  const r = await netdiff({}, {}, { deps: { record: async () => history.slice(), read: async () => reads.shift() } });
  assert.deepEqual(r.diffs, []);
  assert.equal(r.alignedTic, 100);
  assert.equal(r.compared.actors, 2);
});

test("netdiff holds a client's script objects to the server's by index", async () => {
  const rows = (ticks) => ({ "net.state": { consoleplayer: 0 }, "world.actors": { actors: [], objects: [{ i: 2, c: "ModHandler", script: { ticks } }] } });
  const server = await readWorld({ rpc: async (m) => rows([70])[m] }, { sides: false, script: true });
  assert.deepEqual(server.objects, [{ netid: "object 2", c: "ModHandler", player: -1, script: { ticks: [70] } }]);
  assert.deepEqual((await readWorld({ rpc: async (m) => ({ ...rows([1]), "world.actors": { actors: [] } })[m] }, { sides: false })).objects, []);
  const reads = [server, await readWorld({ rpc: async (m) => rows([3])[m] }, { sides: false, script: true })];
  const r = await netdiff({}, {}, { netfields: { "ModHandler.ticks": "all" }, deps: { record: async () => [], read: async () => reads.shift() } });
  assert.deepEqual(r.diffs.map((d) => d.what), ["ModHandler object 2 ticks: [70]/[3] (server/client)"]);
});

test("each client agrees or fails by name", async () => {
  const clients = [{ c: "a", role: "player", player: 0 }, { c: "b", role: "observer", player: 1 }];
  const diff = async (sc, c) => (c === "a" ? { diffs: [], compared: { actors: 2, sectors: 3, sides: 4 } } : { diffs: [{ what: "sector 1: light 1/2 (server/client)" }], compared: {} });
  const r = await clientAgreement("s", clients, "MAP01 lan", diff);
  assert.equal(r.failed, 1);
  assert.equal(r.lines[0], "PASS MAP01 lan player player 0: 2 actors, 3 sectors, 4 sides");
  assert.match(r.lines[1], /^FAIL MAP01 lan observer player 1: 1 difference/);
});

test("a world read takes the players and level, and null from an engine without them", async () => {
  const rows = { "net.state": {}, "world.actors": { actors: [] }, "world.playerstate": { players: [{ i: 0 }] }, "world.levelstate": { level: { gravity: 400 } } };
  const w = await readWorld({ rpc: async (m) => rows[m] }, { sides: false });
  assert.deepEqual(w.players, [{ i: 0 }]);
  assert.deepEqual(w.level, { gravity: 400 });
  const old = await readWorld({ rpc: async (m) => { if (m.startsWith("world.p") || m.startsWith("world.l")) throw new Error("unknown"); return rows[m]; } }, { sides: false });
  assert.equal(old.players, null);
  assert.equal(old.level, null);
});

test("players differ by their shared fields, and the client's own by its health, armor and inventory too", () => {
  const p = (i, more = {}) => ({ i, health: 100, armor: 0, frags: 0, kills: 0, items: 0, secrets: 0, weapon: "Pistol", inventory: [["Clip", 50]], ...more });
  assert.deepEqual(diffPlayers(null, [p(0)], 0), []);
  assert.deepEqual(diffPlayers([p(0), p(1)], [p(0, { health: 50 }), p(1, { health: 10, kills: 2 })], 0).map((d) => d.what),
    ["player 0: health 100/50 (server/client)", "player 1: kills 0/2 (server/client)"]);
  assert.deepEqual(diffPlayers([p(0, { inventory: [["Shell", 20]] })], [p(0)], 0).map((d) => d.what), ['player 0: inventory [["Shell",20]]/[["Clip",50]] (server/client)']);
  assert.deepEqual(diffPlayers([p(2)], [], 0).map((d) => d.what), ["player 2 only on the server"]);
});

test("the level differs field by field", () => {
  assert.deepEqual(diffLevel({ gravity: 800 }, null), []);
  assert.deepEqual(diffLevel({ gravity: 400, monsters: [1, 2] }, { gravity: 800, monsters: [1, 2] }).map((d) => d.what), ["level: gravity 400/800 (server/client)"]);
  assert.deepEqual(diffLevel({ gravity: 400 }, { gravity: 400 }), []);
});

test("a script field reaches every client, or for an owner field the owner and whoever watches them", () => {
  const pawn = { c: "NetPawn", netid: 5, player: 1, health: 100 };
  assert.equal(seesField({ audience: "all" }, { player: -1 }, { player: 0 }), true);
  assert.equal(seesField({ audience: "owner" }, pawn, { player: 1, watching: 1 }), true);
  assert.equal(seesField({ audience: "owner" }, pawn, { player: 0, watching: 1 }), true);
  assert.equal(seesField({ audience: "owner" }, pawn, { player: 0, watching: 0 }), false);
  assert.equal(seesField({ audience: "owner" }, { player: -1 }, { player: -1, watching: -1 }), false);
});

test("script fields differ by audience, unsent values held where a client should not see them", () => {
  const server = [{ c: "NetPawn", netid: 5, player: 1, health: 100, script: { Shown: [3], Secret: [7], other: [1] } }, { c: "NetPawn", netid: 6, player: 0, health: 100 },
    { c: "NetPawn", netid: 9, player: 0, health: 100, script: { shown: [1] } }];
  const expect = { "netpawn.shown": "all", "NetPawn.secret": { audience: "owner", unsent: [0] } };
  const client = (shown, secret) => [{ c: "NetPawn", netid: 5, player: 1, health: 100, script: { shown, SECRET: secret } }, { c: "NetPawn", netid: 6, player: 0, health: 100, script: {} }];
  assert.deepEqual(diffScriptFields(server, client([3], [7]), null, {}), []);
  assert.deepEqual(diffScriptFields(server, client([3], [7]), expect, { player: 1, watching: 1 }), []);
  assert.deepEqual(diffScriptFields(server, client([3], [0]), expect, { player: 0, watching: 0 }), []);
  assert.deepEqual(diffScriptFields(server, client([2], [7]), expect, { player: 0, watching: 0 }).map((d) => d.what),
    ["NetPawn 5 Shown: [3]/[2] (server/client)", "NetPawn 5 Secret: [0]/[7] (unsent/client)"]);
  assert.deepEqual(diffScriptFields(server, [{ c: "NetPawn", netid: 5, player: 1, health: 100 }], expect, { player: 1 }).map((d) => d.what),
    ["NetPawn 5 Shown: [3]/null (server/client)", "NetPawn 5 Secret: [7]/null (server/client)"]);
  assert.deepEqual(diffScriptFields(server, client([3], [5]), { "NetPawn.secret": "owner" }, { player: 0, watching: 0 }), []);
});
