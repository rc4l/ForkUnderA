import { test } from "node:test";
import assert from "node:assert/strict";
import { sampleAt, angleApart, diffActors, diffMap, diffLines, readPaged, readWorld, recordServerHistory, netdiff, movingDiff, recordMoving, watchMoving, MOST_BEHIND, clientAgreement, DEFAULT_TOLERANCE } from "../src/netdiff.mjs";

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
  // [MGOOOOOO] And a zone's reverb, which each client gives itself.
  assert.deepEqual(diffMap({ sectors: [sector(0, { reverb: 2048 })], sides: [] }, { sectors: [sector(0, { reverb: 0 })], sides: [] }).map((x) => x.what), ["sector 0: reverb 2048/0 (server/client)"]);
  assert.deepEqual(diffMap({ sectors: [], sides: [], lines: [{ i: 3, alpha: 1, flags: 0, portal: 7 }] }, { sectors: [], sides: [], lines: [{ i: 3, alpha: 1, flags: 0, portal: 5 }] }).map((x) => x.what), ["line 3: portal 7/5 (server/client)"]);
});

test("a side's texture scales differ part by part, and a row from an older engine has none to differ", () => {
  const scaled = (scales) => ({ sectors: [], sides: [{ i: 0, top: "A", scales }] });
  assert.deepEqual(diffMap(scaled([1, 1, 0.6, 0.6, 1, 1]), scaled([1, 1, 0.6, 0.6, 1, 1])), []);
  assert.deepEqual(diffMap(scaled([1, 1, 0.6, 0.6, 1, 1]), scaled([1, 1, -1, 0.6, 1, 1])).map((x) => x.what),
    ["side 0: scales 1,1,0.6,0.6,1,1/1,1,-1,0.6,1,1 (server/client)"]);
  assert.deepEqual(diffMap(scaled(undefined), scaled(undefined)), []);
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

test("movingDiff holds all of a client's actors against the server at one tic, up to MOST_BEHIND back", () => {
  const at = (x, y) => [actor(1, { x }), actor(2, { y }), actor(5, { player: 1 })];
  const history = Array.from({ length: 10 }, (_, k) => ({ tic: 91 + k, actors: at(8 * k, 8 * k) }));
  const run = (x, y, tic = 100, still = true) => movingDiff(history, { net: { serverTic: tic, consoleplayer: 1 }, actors: [actor(1, { x }), actor(2, { y }), actor(5, { player: 1, x: 900 })], still });
  for (let back = 0; back <= MOST_BEHIND; back++) assert.deepEqual(run(72 - 8 * back, 72 - 8 * back), []);
  const past = 72 - 8 * (MOST_BEHIND + 1);
  assert.deepEqual(run(past, past).map((d) => d.apart), [8, 8]);
  // [Doruk-Aksoy] Left out, an actor neither differs nor chooses the tic.
  const some = { net: { serverTic: 100, consoleplayer: 1 }, actors: [actor(1, { x: 64 }), actor(2, { y: 900 })], still: true };
  assert.deepEqual(movingDiff(history, some, { among: (a) => a.netid === 1 }), []);
  // [Doruk-Aksoy] One actor a tic behind the other is no agreement, whichever tic it is held against.
  assert.deepEqual(run(72, 64).map((d) => d.apart), [8]);
  assert.deepEqual(run(88, 72).map((d) => d.apart), [16]);
  assert.equal(run(72, 72, 100, false), null);
  assert.equal(run(72, 72, 101), null);
  assert.equal(run(0, 0, 91), null);
});

// [Doruk-Aksoy] A client whose facings are a tic from its places agrees on either alone and on no tic for both.
test("recordMoving's one watch can be asked about places and about facings, each at the tic that fits it", async () => {
  let clock = 0;
  const history = Array.from({ length: 10 }, (_, k) => ({ tic: 91 + k, actors: [actor(1, { x: 8 * k, angle: 10 * k })] }));
  const client = { rpc: async (method) => (method === "net.state" ? { serverTic: 100, consoleplayer: 1 } : { actors: [actor(1, { x: 64, angle: 70 })] }) };
  const ask = await recordMoving({}, [client], { seconds: 0.2, deps: { record: async () => history, sleep: async (ms) => { clock += ms; }, now: () => clock } });
  const told = (tolerance) => ask({ tolerance: { ...DEFAULT_TOLERANCE, ...tolerance } })[0].flat().length;
  assert.deepEqual([told({ pos: 0, angle: 360 }), told({ pos: Infinity }), told({ pos: 0 })], [0, 0, 1]);
});

test("watchMoving reads every client until the time is up and keeps the readings that can be judged", async () => {
  let clock = 0;
  const history = Array.from({ length: 10 }, (_, k) => ({ tic: 91 + k, actors: [actor(1, { x: 8 * k })] }));
  const client = (x, tics) => ({ rpc: async (method) => (method === "net.state" ? { serverTic: tics.shift() ?? 100, consoleplayer: 1 } : x === null ? null : { actors: [actor(1, { x })] }) });
  const deps = { record: async (sc, { seconds }) => { assert.equal(seconds, 2); return history; }, sleep: async (ms) => { clock += ms; }, now: () => clock };
  const [near, far, none] = await watchMoving({}, [client(64, [100, 101]), client(80, []), client(null, [])], { seconds: 1, deps });
  assert.ok(near.length >= 1 && near.every((d) => d.length === 0));
  assert.equal(near.length, far.length - 1);
  assert.deepEqual(far[0].map((d) => d.apart), [8]);
  assert.deepEqual(none[0].map((d) => d.what), ["DoomImp 1 only on the server"]);
});

// [Doruk-Aksoy] A client whose tics run on the game thread answers only between two of them, so calls sent one after another are each answered a tic apart.
test("watchMoving judges a client that answers one batch of calls a tic", async () => {
  let clock = 0, tic = 100, batch = null;
  const history = Array.from({ length: 200 }, (_, k) => ({ tic: 90 + k, actors: [actor(1, { x: 8 })] }));
  const rpc = async (method) => {
    batch ??= new Promise((done) => setImmediate(() => { batch = null; done(++tic); }));
    const serverTic = await batch;
    return method === "net.state" ? { serverTic, consoleplayer: 1 } : { actors: [actor(1, { x: 8 })] };
  };
  const deps = { record: async () => history, sleep: async (ms) => { clock += ms; }, now: () => clock };
  const [rounds] = await watchMoving({}, [{ rpc }], { seconds: 1, deps });
  assert.deepEqual(rounds, [[], [], [], []]);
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

test("each client agrees or fails by name", async () => {
  const clients = [{ c: "a", role: "player", player: 0 }, { c: "b", role: "observer", player: 1 }];
  const diff = async (sc, c) => (c === "a" ? { diffs: [], compared: { actors: 2, sectors: 3, sides: 4 } } : { diffs: [{ what: "sector 1: light 1/2 (server/client)" }], compared: {} });
  const r = await clientAgreement("s", clients, "MAP01 lan", diff);
  assert.equal(r.failed, 1);
  assert.equal(r.lines[0], "PASS MAP01 lan player player 0: 2 actors, 3 sectors, 4 sides");
  assert.match(r.lines[1], /^FAIL MAP01 lan observer player 1: 1 difference/);
});
