import { test } from "node:test";
import dgram from "node:dgram";
import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS, serverArgs, clientArgs, clientLaunch, clientCvars, envClientCvars, perClient, clientRoles, clientPlaying, clientSeesItselfPlaying, launchNetplay, addClient, joinThroughBrowser, joinFromConsole, connectRefused, seamViolations, fillMisses, replicationMisses, fireUntilDead, joinGame, closeNetplay, netplaySession, netplayOptionsFromFlags, NETPLAY_BRIDGE_PORT, NETPLAY_GAME_PORT, writeNetplaySession, readNetplaySession, connectionTrouble, withTrouble, setCrash, memberName, gamePortFor, assertGamePort, readEngineLog, udpPortFree, portFreeWithin } from "../src/netplay.mjs";

// [Doruk-Aksoy] A server that found its game port taken binds the next one up, so its clients would join whichever engine holds the asked one.
test("a server that bound another game port than it was asked for stops the set, and a game port follows its bridge port", async () => {
  assert.equal(gamePortFor(NETPLAY_BRIDGE_PORT), NETPLAY_GAME_PORT);
  assert.equal(gamePortFor(7891), 10891);
  const fell = "NETWORK_Construct: Couldn't bind to 10840. Binding to 10841 instead...\r\nIP address 127.0.0.1:10841\r\n";
  assert.throws(() => assertGamePort(fell, 10840), /game port 10840 is held by another engine \(this server bound 10841 instead\)/);
  assert.doesNotThrow(() => assertGamePort(fell, 10950), "another port's fallback is not this server's");
  assert.doesNotThrow(() => assertGamePort("IP address 127.0.0.1:10840\r\n", 10840));
  assert.doesNotThrow(() => assertGamePort(undefined, 10840));
  assert.equal(readEngineLog({}), "");
  assert.equal(readEngineLog({ log: "/nowhere/engine.log" }), "");
  const f = fakes();
  await assert.rejects(launchNetplay({ players: 1, basePort: 7900, gamePort: 10840 }, { ...f.deps, readLog: () => fell }), /held by another engine/);
  assert.deepEqual(f.execs, [], "no client joins a server on the wrong port");
  assert.deepEqual(f.stopped, [7900, 7901], "the client booted beside it stops with it");
  const held = fakes();
  await assert.rejects(launchNetplay({ players: 1, basePort: 7900, gamePort: 10840 }, { ...held.deps, portFree: async (p) => p !== 10840, portWaitMs: 0 }), /game port 10840 is held by another engine/);
  assert.equal(held.launched.length, 0, "a game port held before the set launches nothing, since its first client connects while the server boots");
  assert.equal(netplayOptionsFromFlags({ port: "7891" }).gamePort, 10891);
  assert.equal(netplayOptionsFromFlags({ port: "7891", "game-port": "10999" }).gamePort, 10999);
});

test("a UDP port is free until a socket holds it on loopback", async () => {
  const s = dgram.createSocket("udp4");
  await new Promise((r) => s.bind(0, "127.0.0.1", r));
  const { port } = s.address();
  assert.equal(await udpPortFree(port), false);
  await new Promise((r) => s.close(r));
  assert.equal(await udpPortFree(port), true);
});

test("a client's log gives the reason it never got in, and an error carries it", () => {
  assert.equal(connectionTrouble("Connecting to 127.0.0.1:10840\r\nToo many connections from your IP.\r\nupdate check"), "Too many connections from your IP.");
  assert.match(connectionTrouble("CLIENT_CheckForMissingPackets: Missing more than 2048 packets (last parsed 3, highest received 9000). Unable to recover."), /Unable to recover/);
  assert.equal(connectionTrouble("Connected!\nLevel authenticated!"), null);
  assert.equal(connectionTrouble(undefined), null);
  assert.equal(withTrouble(new Error("never reached GS_LEVEL"), "Server is full.").message, 'never reached GS_LEVEL: the client says "Server is full."');
  const e = new Error("x");
  assert.equal(withTrouble(e, "fine"), e);
});

test("a client that fails to come up is named with its log's reason", async () => {
  const set = { basePort: 7900, gamePort: 10950, iwad: "w", files: [], server: { c: { rpc: async () => ({}) } }, clients: [] };
  const deps = { launch: async () => ({ port: 7901, log: "x.log" }), connect: async () => ({ rpc: async () => ({}), close() {} }),
    waitInLevel: async () => { throw new Error("instance never reached GS_LEVEL"); }, readLog: () => "Too many connections from your IP.", timeoutMs: 1000 };
  await assert.rejects(addClient(set, { role: "latejoin" }, deps), /never reached GS_LEVEL: the client says "Too many connections from your IP\."/);
});

test("a server hosts on its game port on loopback with no announcing and cheats from launch", () => {
  assert.deepEqual(serverArgs({ files: ["a.wad"], gamePort: 10900 }),
    ["-file", "a.wad", "-host", "-port", "10900", "+sv_broadcast", "0", "+sv_fua_serverregistry_announce", "0", "+sv_cheats", "1", "+sv_maxclientsperip", "0", "-useip", "127.0.0.1"]);
  assert.equal(serverArgs().includes("-file"), false);
  assert.equal(serverArgs({ broadcast: true }).includes("+sv_broadcast"), false);
  assert.deepEqual(serverArgs({ cheats: false }).slice(-6, -4), ["+sv_cheats", "0"], "a server without cheats closes its clients' dev-mode tools");
});

test("a client joins on loopback, on another backend API when asked", () => {
  assert.deepEqual(clientArgs({ files: ["a.wad"] }), ["-file", "a.wad", "-useip", "127.0.0.1"]);
  assert.deepEqual(clientArgs({ api: "webgpu" }), ["-useip", "127.0.0.1", "-webgpu"]);
  assert.deepEqual(clientArgs({ api: "opengl" }), ["-useip", "127.0.0.1", "-opengl"]);
});

test("a client presents unfocused, asks no public registry and takes its fake ping and loss only when set", () => {
  const quiet = { fua_render_in_background: 1, cl_fua_serverregistry_list: "", cl_fua_serverregistrylist_fetch: 0 };
  assert.deepEqual(clientCvars(), quiet);
  assert.deepEqual(clientCvars({ lag: 100, loss: 5, cvars: { cl_unlagged: 1 } }), { ...quiet, fua_net_fakeping: 100, fua_net_fakeloss: 5, cl_unlagged: 1 });
  assert.deepEqual(clientCvars({ jitter: 40 }), { ...quiet, fua_net_fakejitter: 40 });
});

test("per-client values spread from a comma list", () => {
  assert.deepEqual(perClient("100,0", 3), [100, 0, 0]);
  assert.deepEqual(perClient("50", 2), [50, 50]);
  assert.deepEqual(perClient("", 2), [0, 0]);
  assert.deepEqual(perClient(undefined, 1), [0]);
  assert.throws(() => perClient("a,1", 2), /comma-separated numbers/);
  assert.throws(() => perClient("-5", 1), /comma-separated numbers/);
});

test("players launch before observers and a late joiner last", () => {
  assert.deepEqual(clientRoles({ players: 2, observers: 1 }), ["player", "player", "observer"]);
  assert.deepEqual(clientRoles({ players: 1, lateJoin: true }), ["player", "latejoin"]);
  assert.deepEqual(clientRoles(), ["player"]);
});

test("a client plays once the server holds it spawned and not spectating", () => {
  const state = { clients: [{ player: 1, state: "spawned", spectating: false }, { player: 2, state: "spawned", spectating: true }, { player: 3, state: "connected", spectating: false }] };
  assert.equal(clientPlaying(state, 1), true);
  assert.equal(clientPlaying(state, 2), false);
  assert.equal(clientPlaying(state, 3), false);
  assert.equal(clientPlaying(state, 4), false);
  assert.equal(clientPlaying(null, 1), false);
});

// [rc4l] Fake engines: each launch an instance, each connection answering net.state as a joined client would.
function fakes({ failOn = -1 } = {}) {
  const launched = [], execs = [], stopped = [], closed = [];
  let n = 0;
  const players = new Map();
  const launch = async (opts) => {
    if (n === failOn) { n++; throw new Error("launch failed"); }
    const inst = { port: opts.port, token: `t${n}`, pid: 100 + n, opts };
    n++;
    launched.push(inst);
    return inst;
  };
  const rpcs = [];
  let browserAnswersAfter = 0;
  const connect = async (inst) => ({
    inst,
    rpc: async (m, args) => {
      rpcs.push([inst.port, m, args]);
      if (m === "browser.list") return { servers: [{ address: "127.0.0.1:10950", name: browserAnswersAfter-- > 0 ? "" : "srv", lan: true }] };
      if (m !== "net.state") return {};
      if (inst.opts.extraArgs.includes("-host")) return { role: "server", clients: [...players.entries()].map(([p, joined]) => ({ player: p, state: joined ? "spawned" : "connected", spectating: !joined })) };
      const p = launched.indexOf(inst);
      if (!players.has(p)) players.set(p, false);
      return { role: "client", connection: "active", consoleplayer: p };
    },
    close: () => closed.push(inst.port),
  });
  const exec = async (c, text) => { execs.push([c.inst.port, text]); if (text === "join") players.set(launched.indexOf(c.inst), true); return ""; };
  const deps = { launch, connect, exec, waitInLevel: async () => {}, sleep: async () => {}, stop: async (i) => stopped.push(i.port), portFree: async () => true, timeoutMs: 1000 };
  return { deps, launched, execs, stopped, closed, rpcs, answerAfter: (n) => { browserAnswersAfter = n; } };
}

test("a server runs snapshot level 3 unless its own cvars say otherwise, and a client is given no level", async () => {
  const f = fakes();
  await launchNetplay({ players: 1, basePort: 7900, gamePort: 10950 }, f.deps);
  assert.deepEqual(f.launched[0].opts.cvars, SNAP_SERVER_CVARS);
  assert.equal(SNAP_SERVER_CVARS.fua_snap_nolegacy, 3);
  assert.equal(f.launched[1].opts.cvars.fua_snap_nolegacy, undefined);
  const legacy = fakes();
  await launchNetplay({ players: 1, basePort: 7900, gamePort: 10950, cvars: { ...LEGACY_SERVER_CVARS, sv_cheats: 0 } }, legacy.deps);
  assert.deepEqual(legacy.launched[0].opts.cvars, { ...LEGACY_SERVER_CVARS, sv_cheats: 0 });
});

// [Doruk-Aksoy] A netgame anyone hosts must run what the scenarios judge.
test("the engine's own snapshot defaults are the cvars every netgame is tested under", () => {
  const src = readFileSync(new URL("../../../src/zandronum/src/features/net-snapshot/capture.cpp", import.meta.url), "utf8");
  const defaults = Object.fromEntries(Object.keys(SNAP_SERVER_CVARS).map((name) => {
    const value = new RegExp(`CVAR\\((?:Bool|Int), ${name}, (\\w+),`).exec(src)?.[1];
    return [name, value === "true" ? 1 : Number(value)];
  }));
  assert.deepEqual(defaults, SNAP_SERVER_CVARS);
});

test("a set boots its first client beside the server in the map, then each later client once the one before joined, each with its own ping", async () => {
  const f = fakes();
  let launchedByServerUp = 0;
  const waitInLevel = async () => { launchedByServerUp ||= f.launched.length; };
  const set = await launchNetplay({ iwad: "freedoom2.wad", map: "MAP01", files: ["x.wad"], players: 1, observers: 1, lag: "100,0", basePort: 7900, gamePort: 10950 }, { ...f.deps, waitInLevel });
  assert.equal(f.launched.length, 3);
  assert.equal(launchedByServerUp, 2, "the first client was booting before the server was up, and the second was not");
  assert.equal(f.launched[0].opts.map, "MAP01");
  assert.ok(f.launched[0].opts.extraArgs.includes("-host"));
  assert.deepEqual([f.launched[1].opts.connect, f.launched[1].opts.connectArg], ["127.0.0.1:10950", false]);
  assert.equal(f.launched[1].opts.port, 7901);
  assert.equal(f.launched[1].opts.cvars.fua_net_fakeping, 100);
  assert.equal(f.launched[2].opts.cvars.fua_net_fakeping, undefined);
  assert.deepEqual(set.clients.map((c) => c.role), ["player", "observer"]);
  assert.deepEqual(f.execs, [[7901, "join"], [7902, "join"]]);
  const session = netplaySession(set);
  assert.equal(session.server.port, 7900);
  assert.deepEqual(session.clients.map((c) => [c.role, c.port, c.lag, c.jitter, c.player]), [["player", 7901, 100, 0, 1], ["observer", 7902, 0, 0, 2]]);
  await closeNetplay(set, f.deps.stop);
  assert.deepEqual(f.stopped, [7902, 7901, 7900]);
});

test("a client's own extra arguments reach only its launch", async () => {
  const f = fakes();
  const set = await launchNetplay({ players: 1, observers: 1, basePort: 7900, gamePort: 10950, clientExtraArgs: [[], ["-record", "x.cld"]] }, f.deps);
  assert.ok(!f.launched[1].opts.extraArgs.includes("-record"));
  assert.deepEqual([f.launched[1].opts.connect, f.launched[1].opts.connectArg], ["127.0.0.1:10950", false]);
  assert.deepEqual(f.launched[2].opts.extraArgs.slice(-2), ["-record", "x.cld"]);
  assert.deepEqual([f.launched[2].opts.connect, f.launched[2].opts.connectArg], ["127.0.0.1:10950", true], "a recording client connects on its command line, as -record needs");
  await closeNetplay(set, f.deps.stop);
});

// [Doruk-Aksoy] The OpenGL pass plays each netgame with its clients on OpenGL, a late joiner included; the server stays as it was.
test("a set on another API launches every client on it, and only Vulkan without a word", async () => {
  const f = fakes();
  const set = await launchNetplay({ players: 1, basePort: 7900, gamePort: 10950, api: "opengl" }, f.deps);
  assert.equal(set.api, "opengl");
  assert.ok(!f.launched[0].opts.extraArgs.includes("-opengl"), "the server launch is unchanged");
  assert.ok(f.launched[1].opts.extraArgs.includes("-opengl"));
  await addClient(set, { role: "latejoin" }, f.deps);
  assert.ok(f.launched.at(-1).opts.extraArgs.includes("-opengl"), "a client added later runs on the set's API too");
  await closeNetplay(set, f.deps.stop);
  const vk = await launchNetplay({ players: 1, basePort: 7900, gamePort: 10950 }, fakes().deps);
  assert.equal(vk.api, "vulkan");
});

test("a late joiner joins a running set, and a set that fails to launch is torn down", async () => {
  const f = fakes();
  const set = await launchNetplay({ players: 1, basePort: 7900, clientCvars: { fua_copy_prescan_check: 1 } }, f.deps);
  const late = await addClient(set, { role: "latejoin" }, f.deps);
  assert.equal(late.inst.port, 7902);
  assert.equal(set.clients.length, 2);
  assert.equal(late.inst.opts.cvars.fua_copy_prescan_check, 1, "a late joiner takes the cvars the set's clients were launched with");
  const own = await addClient(set, { role: "latejoin", cvars: { cl_unlagged: 1 } }, f.deps);
  assert.equal(own.inst.opts.cvars.fua_copy_prescan_check, undefined, "unless it is given its own");
  assert.equal("userDir" in own.inst.opts, false, "a client keeps its launch's own user folder");
  const returner = await addClient(set, { role: "returner", userDir: "kept" }, f.deps);
  assert.equal(returner.inst.opts.userDir, "kept", "unless it names one an earlier launch wrote");
  const g = fakes({ failOn: 1 });
  await assert.rejects(launchNetplay({ players: 1, basePort: 7900 }, g.deps), /launch failed/);
  assert.deepEqual(g.stopped, [7900]);
});

test("clients added at once each get their own port, and a browser join fetches the server's wads itself", async () => {
  const f = fakes();
  const set = await launchNetplay({ files: ["x.wad"], players: 0, basePort: 7900, gamePort: 10950 }, f.deps);
  f.answerAfter(2);
  const [a, b] = await Promise.all([addClient(set, { files: [], via: "browser" }, f.deps), addClient(set, {}, f.deps)]);
  assert.deepEqual([a.inst.port, b.inst.port], [7901, 7902]);
  assert.equal(a.inst.opts.connect, undefined);
  assert.ok(!a.inst.opts.extraArgs.includes("x.wad") && b.inst.opts.extraArgs.includes("x.wad"));
  assert.deepEqual(f.rpcs.filter((r) => r[0] === 7901 && r[1].startsWith("browser.")).map((r) => [r[1], r[2]?.address]),
    [["browser.add", "127.0.0.1:10950"], ["browser.list", undefined], ["browser.list", undefined], ["browser.list", undefined], ["browser.select", "127.0.0.1:10950"]]);
  assert.deepEqual(f.execs.filter((e) => e[0] === 7901).map((e) => e[1]), ["openmenu ZA_Browser", "fua_join_selected_server", "join"]);
  const lan = await launchNetplay({ players: 0, broadcast: true, cvars: { sv_broadcast: 0 }, basePort: 7900, gamePort: 10950 }, f.deps);
  assert.equal(f.launched.at(-1).opts.cvars.sv_broadcast, 0);
  await launchNetplay({ players: 0, cheats: false, basePort: 7900, gamePort: 10950 }, f.deps);
  assert.ok(f.launched.at(-1).opts.extraArgs.join(" ").includes("+sv_cheats 0"));
  await addClient(lan, { via: "lan" }, f.deps);
  assert.equal(f.rpcs.filter((r) => r[0] === 7901 && r[1] === "browser.add").length, 1, "a LAN join adds nothing by address");
  assert.match(connectionTrouble("Can't find 'm.wad'\nDownloading 2 files to C:/t/\nDownloading m.wad from 127.0.0.1:10950"), /^Downloading 2 files to/);
});

test("a browser that never hears from the server says so", async () => {
  const f = fakes();
  f.answerAfter(1e9);
  const c = await f.deps.connect({ port: 1, opts: { extraArgs: [] } });
  await assert.rejects(joinThroughBrowser(c, "127.0.0.1:10950", { ...f.deps, timeoutMs: 0 }), /the browser never heard back from 127\.0\.0\.1:10950/);
  const queried = { inst: { port: 1 }, rpc: async (m) => (m === "browser.list" ? { servers: [{ address: "127.0.0.1:10950", name: "srv", lan: false }] } : {}) };
  await assert.rejects(joinThroughBrowser(queried, "127.0.0.1:10950", { ...f.deps, timeoutMs: 0 }, { lan: true }), /never heard 127\.0\.0\.1:10950 announce itself on the LAN/);
  f.answerAfter(0);
  const stuck = { inst: { port: 1 }, rpc: async (m) => (m === "browser.list" ? { servers: [{ address: "127.0.0.1:10950", name: "srv" }] } : m === "net.state" ? { connection: "disconnected" } : {}) };
  await assert.rejects(joinThroughBrowser(stuck, "127.0.0.1:10950", { ...f.deps, timeoutMs: 0 }), /never connected to 127\.0\.0\.1:10950 after joining from the browser/);
});

// [Doruk-Aksoy] A typed connect from an engine started offline, the join that restarts it onto the server's files.
test("a console join starts offline and types connect, and says so when it never connects", async () => {
  const f = fakes();
  const set = await launchNetplay({ files: ["x.wad"], players: 0, basePort: 7900, gamePort: 10950 }, f.deps);
  const c = await addClient(set, { via: "console" }, f.deps);
  assert.equal(c.inst.opts.connect, undefined);
  assert.ok(c.inst.opts.extraArgs.includes("x.wad"), "it starts on the set's files");
  assert.deepEqual(f.execs.filter((e) => e[0] === 7901).map((e) => e[1]), ["connect 127.0.0.1:10950", "join"]);
  const stuck = { inst: { port: 1 }, rpc: async (m) => (m === "net.state" ? { connection: "disconnected" } : {}) };
  await assert.rejects(joinFromConsole(stuck, "127.0.0.1:10950", { ...f.deps, timeoutMs: 0 }), /never connected to 127\.0\.0\.1:10950 after typing connect/);
});

test("each instance whose netcode seams another thread entered is named", async () => {
  const set = { server: { c: "s", role: "server", player: -1 }, clients: [{ c: "a", role: "player", player: 0 }, { c: "b", role: "observer", player: 1 }, { c: null, role: "latejoin" }] };
  const said = { s: "0 violations; 0 locks taken while holding another", a: "net/parse  main  9 entries  1 violations\n1 violations, the first in net/parse on the game thread in CLIENT_ParsePacket:1430; 0 locks", b: "Unknown command" };
  assert.deepEqual(await seamViolations(set, async (c) => said[c]), ["player player 0: 1 seam violations, the first in net/parse (game, CLIENT_ParsePacket:1430)"]);
});

test("each client whose render copy missed a change of its map is named with the first", async () => {
  const set = { server: { c: "s", role: "server", player: -1 }, clients: [{ c: "a", role: "player", player: 0 }, { c: "b", role: "latejoin", player: 2 }, { c: "x", role: "observer", player: 1 }, { c: null, role: "latejoin" }] };
  const said = { a: "prescan: 90 fills checked, 0 with the actor list, 0 missed\n",
    b: "prescan: 60 fills checked, 0 with the actor list, 3 missed\n  sides changed with no note, count 3 changed past the tic's end scan or the change logs\n", x: "Unknown command" };
  const asked = [];
  assert.deepEqual(await fillMisses(set, async (c, text) => { asked.push([c, text]); return said[c]; }),
    ["latejoin player 2: its render copy missed 3 changes of the map, the first sides changed with no note, count 3 changed past the tic's end scan or the change logs"]);
  assert.deepEqual(asked.map((a) => a[0]), ["a", "b", "x"], "the server draws nothing, so only the clients are asked");
  assert.deepEqual(await fillMisses({ id: 1 }, async () => ""), [], "a set with no clients names none");
});

test("a server that sent a change late, untouched, is named with the first", () => {
  assert.equal(replicationMisses("replication: 40 rows sent, 0 missed"), "");
  assert.equal(replicationMisses("replication: 40 rows sent, 2 missed, the first line 7 (families 4)"), "the server sent 2 changed rows a tic late, untouched, the first line 7 (families 4)");
  assert.equal(replicationMisses("Unknown command"), "");
});

test("fire is held until the server holds the first live target dead, and let go however it ends", async () => {
  const execs = [];
  const exec = async (c, text) => execs.push(text);
  const quick = { exec, sleep: async () => {} };
  let health = 20;
  const corpse = { c: "ZombieMan", netid: 3, health: -5 };
  const server = { rpc: async () => ({ actors: [corpse, { c: "DoomImp", netid: 4, health: 60 }, { c: "ZombieMan", netid: 5, health: (health -= 10) }] }) };
  assert.equal(await fireUntilDead("p", server, /zombie/i, quick), 5);
  assert.deepEqual(execs, ["+attack", "-attack"]);
  let t = 0;
  const alive = { rpc: async () => ({ actors: [{ c: "ZombieMan", netid: 7, health: 20 }] }) };
  assert.equal(await fireUntilDead("p", alive, /zombie/i, { ...quick, seconds: 1, now: () => (t += 600) }), null);
  assert.equal(execs.at(-1), "-attack");
  let calls = 0;
  const vanishes = { rpc: async () => ({ actors: calls++ ? [] : [{ c: "ZombieMan", netid: 8, health: 20 }] }) };
  assert.equal(await fireUntilDead("p", vanishes, /zombie/i, quick), null);
  execs.length = 0;
  assert.equal(await fireUntilDead("p", { rpc: async () => ({ actors: [corpse] }) }, /zombie/i, quick), null);
  assert.equal(await fireUntilDead("p", { rpc: async () => ({}) }, /zombie/i, quick), null);
  assert.deepEqual(execs, [], "nothing to kill fires nothing");
  health = 20;
  assert.equal(await fireUntilDead("p", server, (a) => a.netid === 5, quick), 5);
});

test("a join is waited on until the server holds the client playing, or reported not to have happened", async () => {
  const execs = [];
  const exec = async (c, text) => execs.push(text);
  let polls = 0;
  const client = { c: { rpc: async () => ({ consoleplayer: 2, connection: polls++ ? "active" : "attempting" }) }, player: -1 };
  const server = { rpc: async () => ({ clients: [{ player: 2, state: "spawned", spectating: false }] }) };
  const r = await joinGame(client, server, { exec, sleep: async () => {}, timeoutMs: 60000 });
  assert.deepEqual([r.joined, client.player, execs], [true, 2, ["join"]]);
  const watching = { rpc: async () => ({ clients: [{ player: 2, state: "spawned", spectating: true }] }) };
  const never = await joinGame({ c: { rpc: async () => null }, player: 0 }, watching, { exec, sleep: async () => {}, timeoutMs: 0 });
  assert.deepEqual([never.joined, never.mine], [false, null]);
  // [rc4l] A join lost to packet loss is asked again once resendMs has passed, and not before.
  execs.length = 0;
  let t = 0, held = 0;
  const lateServer = { rpc: async () => ({ clients: [{ player: 2, state: "spawned", spectating: held++ < 6 }] }) };
  const active = { c: { rpc: async () => ({ consoleplayer: 2, connection: "active" }) }, player: -1 };
  const again = await joinGame(active, lateServer, { exec, sleep: async () => { t += 1000; }, timeoutMs: 60000, resendMs: 3500, now: () => t });
  assert.deepEqual([again.joined, execs], [true, ["join", "join"]]);
});

// [Doruk-Aksoy] netcenterview looked down on the spectator body, then the client's own word of the join gave it a new pawn at pitch 0.
test("a join is waited on until the client too holds itself playing, without asking again", async () => {
  assert.equal(clientSeesItselfPlaying({ connection: "active", spectating: false }), true);
  assert.equal(clientSeesItselfPlaying({ connection: "active" }), true, "a build with no spectating field");
  assert.equal(clientSeesItselfPlaying({ connection: "active", spectating: true }), false);
  assert.equal(clientSeesItselfPlaying({ connection: "attempting", spectating: false }), false);
  assert.equal(clientSeesItselfPlaying(null), false);
  const execs = [];
  let polls = 0;
  const client = { c: { rpc: async () => ({ consoleplayer: 1, connection: "active", spectating: polls++ < 3 }) }, player: -1 };
  const server = { rpc: async () => ({ clients: [{ player: 1, state: "spawned", spectating: false }] }) };
  let t = 0;
  const r = await joinGame(client, server, { exec: async (c, text) => execs.push(text), sleep: async () => { t += 5000; }, timeoutMs: 60000, resendMs: 3500, now: () => t });
  assert.deepEqual([r.joined, r.mine.spectating, polls, execs], [true, false, 4, []]);
});

test("a client the server never holds playing times out", async () => {
  const f = fakes();
  f.deps.exec = async () => "";
  await assert.rejects(launchNetplay({ players: 1 }, { ...f.deps, timeoutMs: 0 }), /never joined the game/);
});

test("a command line's netplay options, with the defaults and the bad values refused", () => {
  const o = netplayOptionsFromFlags({ map: "MAP02", file: "a.wad, b.pk3", players: "2", observers: "1", lag: "100,0", jitter: "0,40", "for-user": true, cvar: "x=1", "server-cvar": "y=2" }, (v) => (v === "x=1" ? { x: "1" } : v === "y=2" ? { y: "2" } : {}));
  assert.deepEqual([o.map, o.files, o.players, o.observers, o.lag, o.jitter, o.forUser, o.clientCvars, o.cvars], ["MAP02", ["a.wad", "b.pk3"], 2, 1, "100,0", "0,40", true, { x: "1" }, { y: "2" }]);
  const d = netplayOptionsFromFlags({});
  assert.deepEqual([d.map, d.files, d.players, d.observers, d.basePort, d.gamePort, d.forUser], ["MAP01", [], 1, 0, NETPLAY_BRIDGE_PORT, NETPLAY_GAME_PORT, false]);
  assert.throws(() => netplayOptionsFromFlags({ players: "two" }), /--players wants a whole number, not two/);
  assert.throws(() => netplayOptionsFromFlags({ port: "-1" }), /--port wants a whole number/);
  assert.throws(() => netplayOptionsFromFlags({ players: "0" }), /at least one client/);
});

test("the running set is recorded and read back, and a missing record names the command that makes one", () => {
  let held = null;
  writeNetplaySession({ gamePort: 1 }, "f", (f, text) => { held = text; });
  assert.deepEqual(readNetplaySession("f", () => held), { gamePort: 1 });
  assert.throws(() => readNetplaySession("f", () => { throw new Error("ENOENT"); }), /start one with fuactl netplay/);
});

test("a set names the first of its instances that left a crash log, and none when none did", () => {
  const text = "=== MCP ENGINE CRASH ===\nsignal: 11 SIGSEGV\npid: 1\n\nbacktrace:\n0   forkundera   0x1 ZatPoint + 12\n";
  const _fs = { existsSync: (p) => p === "/l/server.log.crash", readFileSync: () => text };
  const set = { server: { role: "server", inst: { log: "/l/server.log" } }, clients: [{ role: "player", player: 0, inst: { log: "/l/client.log" } }] };
  assert.equal(setCrash(set, _fs).message, "server engine crashed -- /l/server.log.crash\n  signal: 11 SIGSEGV\n  0   forkundera   0x1 ZatPoint + 12");
  const clientOnly = { existsSync: (p) => p === "/l/client.log.crash", readFileSync: () => text };
  assert.match(setCrash(set, clientOnly).message, /^player player 0 engine crashed -- \/l\/client\.log\.crash/);
  assert.equal(setCrash(set, { existsSync: () => false }), null);
  assert.equal(setCrash({ server: null, clients: [] }, _fs), null);
  assert.equal(setCrash(null, _fs), null);
  assert.equal(memberName({ role: "observer", player: -1 }), "observer");
});

// [rc4l] A stopped engine's port frees a moment after it is gone, so the check waits for it rather than failing at once.
test("portFreeWithin waits for a port that frees, and gives up on one that stays held", async () => {
  let asks = 0;
  assert.equal(await portFreeWithin(async () => ++asks >= 3, 10840, 1000, async () => {}), true);
  assert.equal(asks, 3);
  let waits = 0;
  assert.equal(await portFreeWithin(async () => false, 10840, 300, async () => { waits++; }), false);
  assert.equal(waits, 3);
  assert.equal(await portFreeWithin(async () => false, 10840, 0, async () => { throw new Error("waited"); }), false);
});

test("a client launch can run another binary and seed its ini, and names neither unless asked", () => {
  const set = { iwad: "f.wad", gamePort: 10950, basePort: 7870, files: [], api: "vulkan" };
  const plain = clientLaunch(set, 0, {});
  assert.equal("engine" in plain, false);
  assert.equal("startCvars" in plain, false);
  const other = clientLaunch(set, 1, { engine: "C:/x/forkundera.exe", startCvars: { autoloadlights: "false" } });
  assert.equal(other.engine, "C:/x/forkundera.exe");
  assert.deepEqual(other.startCvars, { autoloadlights: "false" });
  assert.equal(other.port, 7872);
});

// [Doruk-Aksoy] A suite ran again with one client cvar switched had no way to reach every set's clients, late joiners included.
test("FUACTL_CLIENT_CVARS reaches every client before a scenario's own cvars, and refuses a pair with no name", () => {
  const env = { FUACTL_CLIENT_CVARS: "fua_client_gamethread=1, x=a=b" };
  assert.deepEqual(envClientCvars(env), { fua_client_gamethread: "1", x: "a=b" });
  assert.deepEqual(envClientCvars({}), {});
  assert.equal(clientCvars({}, env).fua_client_gamethread, "1");
  assert.equal(clientCvars({ cvars: { fua_client_gamethread: 0 } }, env).fua_client_gamethread, 0, "the scenario's own value wins");
  assert.throws(() => envClientCvars({ FUACTL_CLIENT_CVARS: "=1" }), /k=v pairs/);
});

// [Kaori-Chani] A client that is refused by a server: each connect waits for its own refusal, and one that never comes ends the tries.
test("connectRefused counts a client's refusals and stops at the first that never comes", async () => {
  const set = { basePort: 7840, gamePort: 10840, iwad: "x.wad", files: [], clientCvars: { a: 1 }, clients: [] };
  const typed = [], launched = [];
  let log = "", refuses = 2;
  const deps = { launch: async (opts) => { launched.push(opts); return { log: "l" }; }, connect: async () => ({ close() {} }), sleep: async () => {}, readLog: () => log, timeoutMs: 400,
    exec: async (_c, text) => { typed.push(text); if (typed.length <= refuses) log += "Incorrect password.\n"; } };
  assert.equal(await connectRefused(set, "Incorrect password.", { tries: 2, cvars: { cl_password: "no" } }, deps), 2);
  assert.deepEqual(typed, ["connect 127.0.0.1:10840", "connect 127.0.0.1:10840"]);
  assert.equal(launched[0].cvars.cl_password, "no");
  assert.equal(launched[0].connect, undefined, "it joins from the console, not its command line");
  assert.equal(set.clients[0].role, "refused");
  typed.length = 0; log = ""; refuses = 1;
  assert.equal(await connectRefused(set, "Incorrect password.", { tries: 3 }, deps), 1);
  assert.equal(launched[1].port, 7842);
  assert.equal(launched[1].cvars.a, 1);
  assert.ok(!launched[1].extraArgs.includes("-file"), "without files of its own it loads the set's, here none");
  typed.length = 0; log = "";
  assert.equal(await connectRefused(set, "Incorrect password.", { files: ["other.wad"] }, deps), 1);
  assert.deepEqual(launched[2].extraArgs.slice(0, 2), ["-file", "other.wad"]);
});
