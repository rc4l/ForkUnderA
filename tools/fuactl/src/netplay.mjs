// [rc4l] A netgame for tests on loopback: a locked server hosting a map and clients that join it as players or as observers (players another player is judged by), each with its own simulated ping and loss, torn down together.
import fs from "node:fs";
import dgram from "node:dgram";
import { launchInstance, stopInstance } from "./launch.mjs";
import { attach } from "./session.mjs";
import * as cap from "./capture.mjs";
import { scaled } from "./timeouts.mjs";
import { parseSeamReport } from "./seams.mjs";
import { parsePrescanReport } from "./copycheck.mjs";
import { crashedError, apiArgs } from "./play.mjs";

export const NETPLAY_BRIDGE_PORT = 7820;
export const NETPLAY_GAME_PORT = 10820;
// [Doruk-Aksoy] The server cvars every netgame runs under unless its own say otherwise: snapshot level 3, the engine's own defaults.
export const SNAP_SERVER_CVARS = { fua_snap: 1, fua_snap_send: 1, fua_snap_nolegacy: 3 };
// [Doruk-Aksoy] The server cvars that run the legacy commands alone, the snapshot netcode off.
export const LEGACY_SERVER_CVARS = { fua_snap: 0, fua_snap_send: 0, fua_snap_nolegacy: 0 };
// [Kaori-Chani] Whether a config's server runs snapshot level 3, its level a string under --matrix,
// which lays it on a legacy config too, whose snapshot stays off.
// [Doruk-Aksoy] One that names no level runs at SNAP_SERVER_CVARS' own.
export const atLevel3 = (config) => {
  const cvars = { ...SNAP_SERVER_CVARS, ...(config?.serverCvars || {}) };
  return Number(cvars.fua_snap_nolegacy) === 3 && Number(cvars.fua_snap) !== 0;
};
// [MGOOOOOO] The cvars of the level below, the default until then, which a server may still ask for.
export const LEVEL2_SNAP_CVARS = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 2 };
// [MGOOOOOO] Whether a client of a config's server plays the other players a tic at a time and tells which tic it drew, as from snapshot level 2.
export const playsPlayers = (config) => {
  const cvars = { ...SNAP_SERVER_CVARS, ...(config?.serverCvars || {}) };
  return Number(cvars.fua_snap_nolegacy) >= 2 && Number(cvars.fua_snap) !== 0;
};

// [Doruk-Aksoy] The game port a netgame on bridge port `port` hosts on, 3000 above it as the defaults are, so sets on different bridge ports never share one.
export function gamePortFor(port) {
  return port + 3000;
}

// [Doruk-Aksoy] An engine's log as far as it has written it, or nothing before it has one.
export function readEngineLog(inst) {
  return inst?.log && fs.existsSync(inst.log) ? fs.readFileSync(inst.log, "utf8") : "";
}

// [Doruk-Aksoy] Throws when a server's log says it bound another game port than gamePort, which the engine does when another engine holds it, since its clients would then join that engine.
export function assertGamePort(logText, gamePort) {
  const m = /Couldn't bind to (\d+)\. Binding to (\d+) instead/.exec(String(logText ?? ""));
  if (m && Number(m[1]) === gamePort) throw new Error(`game port ${gamePort} is held by another engine (this server bound ${m[2]} instead), so its clients would join that one: run on another --port`);
}

// [rc4l] A server's arguments: its wads, -host on the game port (a +port cvar is ignored), no announcing to the registry and none on the LAN unless broadcast (then left to its cvar), sv_cheats from launch, on unless cheats is false (a latched change reaches its clients only with the next map), any number of clients from one address (every client of a set is 127.0.0.1), and loopback only.
export function serverArgs({ files = [], gamePort = NETPLAY_GAME_PORT, broadcast = false, cheats = true } = {}) {
  return [...(files.length ? ["-file", ...files] : []), "-host", "-port", String(gamePort), ...(broadcast ? [] : ["+sv_broadcast", "0"]), "+sv_fua_serverregistry_announce", "0",
    "+sv_cheats", cheats ? "1" : "0", "+sv_maxclientsperip", "0", "-useip", "127.0.0.1"];
}

// [rc4l] A client's arguments: its wads, loopback only, and the WebGPU backend when asked.
export function clientArgs({ files = [], api = "vulkan" } = {}) {
  return [...(files.length ? ["-file", ...files] : []), "-useip", "127.0.0.1", ...apiArgs(api)];
}

// [Doruk-Aksoy] The cvars FUACTL_CLIENT_CVARS ("k=v,k2=v2") gives every client of every set, so a whole suite runs again with one switched.
export function envClientCvars(env = process.env) {
  const out = {};
  for (const pair of String(env.FUACTL_CLIENT_CVARS ?? "").split(",").map((s) => s.trim()).filter(Boolean)) {
    const at = pair.indexOf("=");
    if (at <= 0) throw new Error(`FUACTL_CLIENT_CVARS expects k=v pairs, not "${pair}"`);
    out[pair.slice(0, at)] = pair.slice(at + 1);
  }
  return out;
}

// [rc4l] A client's cvars: presenting without the focus, no public server registry to ask, its fake ping, loss and jitter when set, then the caller's.
// [Doruk-Aksoy] FUACTL_CLIENT_CVARS's come before the caller's, which a scenario's own config keeps.
export function clientCvars({ lag = 0, loss = 0, jitter = 0, cvars = {} } = {}, env = process.env) {
  return { fua_render_in_background: 1, cl_fua_serverregistry_list: "", cl_fua_serverregistrylist_fetch: 0, ...(lag > 0 ? { fua_net_fakeping: lag } : {}), ...(loss > 0 ? { fua_net_fakeloss: loss } : {}),
    ...(jitter > 0 ? { fua_net_fakejitter: jitter } : {}), ...envClientCvars(env), ...cvars };
}

// [rc4l] One value per client from a comma list, "100,0" for the first two, a lone value for every client, the last given for any past the list.
export function perClient(spec, count) {
  const values = String(spec ?? "").split(",").map((s) => s.trim()).filter((s) => s !== "").map(Number);
  if (values.some((v) => !Number.isFinite(v) || v < 0)) throw new Error(`expected comma-separated numbers of 0 or more, not "${spec}"`);
  return Array.from({ length: count }, (_, i) => (values.length ? values[Math.min(i, values.length - 1)] : 0));
}

// [rc4l] The clients a set launches in order: players first, then observers, the late joiner last when asked.
export function clientRoles({ players = 1, observers = 0, lateJoin = false } = {}) {
  const roles = [...Array(players).fill("player"), ...Array(observers).fill("observer")];
  if (lateJoin) roles.push("latejoin");
  return roles;
}

// [rc4l] Whether the server holds the client playing (spawned and not spectating), from its net.state.
export function clientPlaying(serverState, player) {
  const row = (serverState?.clients || []).find((c) => c.player === player);
  return !!row && row.state === "spawned" && !row.spectating;
}

// [rc4l] Why a client's log says it never got in, from the refusals cl_main.cpp prints and its own quit, or null.
const REFUSALS = /Too many connections from your IP|Server is full|Incorrect password|Failed connect\.|Couldn't connect\.|authentication failed|could not confirm who you are|already playing on your account|rejected the userinfo|Unknown error code|Unable to recover|Can't join|Won't download|No usable download sites|Downloading \d+ files? to/i;
export function connectionTrouble(logText) {
  return String(logText ?? "").split(/\r?\n/).find((l) => REFUSALS.test(l))?.trim() || null;
}

// [rc4l] An error about a client, with the reason its log gives when it has one.
export function withTrouble(error, logText) {
  const why = connectionTrouble(logText);
  return why ? new Error(`${error.message}: the client says "${why}"`) : error;
}

// [rc4l] A join as a player makes one from the browser: the server added by address and queried (or, with lan, heard announcing itself), picked once it answers, then fua_join_selected_server, which fetches what the client lacks and reloads onto the server's wads.
export async function joinThroughBrowser(c, address, deps = {}, { lan = false } = {}) {
  const { exec = cap.exec, sleep = cap.sleep, timeoutMs = scaled(60000) } = deps;
  // [rc4l] The browser on screen, as a player has it, so a finished download joins at once rather than waiting to be come back to.
  await exec(c, "openmenu ZA_Browser");
  if (!lan) await c.rpc("browser.add", { address });
  const deadline = Date.now() + timeoutMs;
  while (!((await c.rpc("browser.list", {}))?.servers || []).some((s) => s.address === address && s.name && (!lan || s.lan))) {
    if (Date.now() > deadline) throw new Error(lan ? `the browser never heard ${address} announce itself on the LAN` : `the browser never heard back from ${address}`);
    await sleep(250);
  }
  await c.rpc("browser.select", { address });
  await exec(c, "fua_join_selected_server");
  await waitConnected(c, `never connected to ${address} after joining from the browser`, { sleep, deadline });
}

// [rc4l] Connected, since the title's demo is a level too and a download comes first.
async function waitConnected(c, failure, { sleep, deadline }) {
  while ((await c.rpc("net.state", {}).catch(() => ({})))?.connection !== "active") {
    if (Date.now() > deadline) throw new Error(failure);
    await sleep(250);
  }
}

// [Doruk-Aksoy] A join typed at the console of an engine already running offline, which restarts it when it has to change files.
export async function joinFromConsole(c, address, deps = {}) {
  const { exec = cap.exec, sleep = cap.sleep, timeoutMs = scaled(60000) } = deps;
  await exec(c, `connect ${address}`);
  await waitConnected(c, `never connected to ${address} after typing connect`, { sleep, deadline: Date.now() + timeoutMs });
}

// [rc4l] Launches one client into a set, joins it to the game and waits until the server holds it playing; via "browser" joins from the browser by address, "lan" from its LAN listing and "console" by a typed connect, and files replaces the set's wads, empty for a client that has to fetch them.
// [Doruk-Aksoy] userDir names the client's user folder (features/userdir), for a client that has to find what an earlier launch left there.
// [Doruk-Aksoy] The launch of the set's client in slot index, connecting on its command line unless it joins from the browser.
// [Doruk-Aksoy] engine runs one client from another binary, and startCvars go in its ini for settings read before the files load (features/stock-extras).
export function clientLaunch(set, index, { lag = 0, loss = 0, jitter = 0, cvars = set.clientCvars || {}, forUser = false, files = set.files, via = "connect", args = [], userDir, engine, startCvars } = {}) {
  // [rc4l] -record starts a clientside demo only beside -connect on the command line, so a recording client connects that way.
  const reach = via === "browser" || via === "lan" || via === "console" ? {} : { connect: `127.0.0.1:${set.gamePort}`, connectArg: via === "launch" || args.includes("-record") };
  return { port: set.basePort + 1 + index, iwad: set.iwad, extraArgs: [...clientArgs({ ...set, files }), ...args], cvars: clientCvars({ lag, loss, jitter, cvars }), allowOsInput: forUser, ...(userDir ? { userDir } : {}), ...(engine ? { engine } : {}), ...(startCvars ? { startCvars } : {}), ...reach };
}

// [Doruk-Aksoy] booted is the slot's instance when it was launched already (clientLaunch), as a set's first client is beside its server.
export async function addClient(set, spec = {}, deps = {}) {
  const { role = "player", lag = 0, loss = 0, jitter = 0, via = "connect", booted = null } = spec;
  const { launch = launchInstance, connect = attach, waitInLevel = cap.waitInLevel, exec = cap.exec, sleep = cap.sleep, timeoutMs = scaled(60000) } = deps;
  const index = set.clients.length;
  // [rc4l] The slot is taken before the launch, so clients added at once each get their own port.
  const client = { inst: null, c: null, role, lag, loss, jitter, player: -1 };
  set.clients.push(client);
  const address = `127.0.0.1:${set.gamePort}`;
  const fromBrowser = via === "browser" || via === "lan";
  const inst = client.inst = booted || await launch(clientLaunch(set, index, spec));
  const readLog = deps.readLog || readEngineLog;
  try {
    client.c = await connect(inst);
    if (fromBrowser) await joinThroughBrowser(client.c, address, { exec, sleep, timeoutMs }, { lan: via === "lan" });
    if (via === "console") await joinFromConsole(client.c, address, { exec, sleep, timeoutMs });
    await waitInLevel(client.c, timeoutMs);
  } catch (e) {
    throw withTrouble(e, readLog(inst));
  }
  // [rc4l] A client arrives a spectator, which the server sends only keepalives.
  const { joined, mine } = await joinGame(client, set.server.c, { exec, sleep, timeoutMs });
  if (!joined) throw withTrouble(new Error(`client ${index} (${role}) never joined the game: ${JSON.stringify(mine)}`), readLog(inst));
  return client;
}

// [Kaori-Chani] A client of the set that types connect `tries` times and is refused each time: how many refusals its log gave, each a line holding `refusal`, stopping at the first that never came.
export async function connectRefused(set, refusal, { tries = 1, cvars = set.clientCvars || {}, files = set.files } = {}, deps = {}) {
  const { launch = launchInstance, connect = attach, exec = cap.exec, sleep = cap.sleep, readLog = readEngineLog, timeoutMs = scaled(30000) } = deps;
  const client = { inst: null, c: null, role: "refused", player: -1 };
  set.clients.push(client);
  client.inst = await launch(clientLaunch(set, set.clients.length - 1, { via: "console", cvars, files }));
  client.c = await connect(client.inst);
  const refusals = () => readLog(client.inst).split(refusal).length - 1;
  for (let i = 1; i <= tries; i++) {
    await exec(client.c, `connect 127.0.0.1:${set.gamePort}`);
    for (let left = timeoutMs; refusals() < i; left -= 200) {
      if (left <= 0) return i - 1;
      await sleep(200);
    }
  }
  return tries;
}

// [Doruk-Aksoy] Whether a client's own net.state says it is in and playing: a test acting before then acted on its spectator body, which the server's word of the join then replaced (a look lost to a pitch-0 pawn); a build with no spectating field is taken at its connection.
export function clientSeesItselfPlaying(mine) {
  return mine?.connection === "active" && mine?.spectating !== true;
}

const ticOf = async (c) => (await c.rpc("sim.tic").catch(() => ({}))) || {};

// [rc4l] Until a client is connected and in a level on map: whether it showed the intermission on the way, pressing use through one as a player does.
export async function arriveOn(c, map, timeoutMs) {
  let sawIntermission = false;
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const t = await ticOf(c);
    if (t.gamestate === cap.GS_INTERMISSION) {
      sawIntermission = true;
      await cap.exec(c, "+use", { quietMs: 60 });
      await cap.exec(c, "-use", { quietMs: 60 });
    } else if (t.inlevel && t.map === map && (await c.rpc("net.state", {}))?.connection === "active") return { sawIntermission, map: t.map };
    await cap.sleep(150);
  }
  return { sawIntermission, map: (await ticOf(c)).map };
}

// [rc4l] A connected client asks to play, again each resendMs as a player would (a client's commands ride its unreliable packet, so a lossy one loses a join, and the server refuses another within 3 seconds), until its server holds it playing: whether it did, with what the client last said of itself.
// [Doruk-Aksoy] And until the client holds itself playing, a round trip after the server does, longer when that word is lost and sent again.
export async function joinGame(client, server, { exec = cap.exec, sleep = cap.sleep, timeoutMs = scaled(60000), resendMs = 3500, now = () => Date.now() } = {}) {
  const deadline = now() + timeoutMs;
  for (let asked = -Infinity; ;) {
    const mine = await client.c.rpc("net.state", {});
    client.player = mine?.consoleplayer ?? -1;
    const serverHolds = mine?.connection === "active" && clientPlaying(await server.rpc("net.state", {}), client.player);
    if (serverHolds && clientSeesItselfPlaying(mine)) return { joined: true, mine };
    // [Doruk-Aksoy] Asked again only while the server does not hold it playing, since one it holds is only waiting on its own word.
    if (!serverHolds && now() - asked >= resendMs) { await exec(client.c, "join"); asked = now(); }
    if (now() > deadline) return { joined: false, mine };
    await sleep(250);
  }
}

// [rc4l] A member of a set by its role and, once it joined, its player number.
export function memberName(m) {
  return `${m.role}${m.player >= 0 ? ` player ${m.player}` : ""}`;
}

// [rc4l] The first instance of a set that left a crash log, as an error naming who crashed and its first frames, else null.
export function setCrash(set, _fs = fs) {
  for (const m of [set?.server, ...(set?.clients || [])]) {
    const crashed = m && crashedError(m.inst, null, _fs);
    if (crashed) return new Error(`${memberName(m)} ${crashed.message}`);
  }
  return null;
}

// [rc4l] Each instance of a set whose seams a thread their owner does not allow entered, as "who: first (count)", since the netcode's seams run only in a netgame.
export async function seamViolations(set, exec = cap.exec) {
  const out = [];
  for (const m of [set.server, ...set.clients]) {
    if (!m?.c) continue;
    const r = parseSeamReport(await exec(m.c, "fua_seams"));
    if (r.differed > 0) out.push(`${memberName(m)}: ${r.differed} seam violations, the first in ${r.first}`);
  }
  return out;
}

// [Doruk-Aksoy] Each client whose fills the change logs left short of the whole-map compare (fua_copy_prescan_check), as "who: count missed, the first".
export async function fillMisses(set, exec = cap.exec) {
  const out = [];
  for (const m of set.clients || []) {
    if (!m?.c) continue;
    const r = parsePrescanReport(await exec(m.c, "fua_copy_prescan_report", { quietMs: 400 }));
    if (r.differed > 0) out.push(`${memberName(m)}: its render copy missed ${r.differed} changes of the map, the first ${r.first}`);
  }
  return out;
}

// [rc4l] What fua_net_replication says a server sent late, a change no Touch marked, or "" when nothing was.
export function replicationMisses(text) {
  const m = /replication: (\d+) rows sent, (\d+) missed(?:, the first (.+))?/.exec(String(text ?? ""));
  return m && Number(m[2]) > 0 ? `the server sent ${m[2]} changed rows a tic late, untouched, the first ${m[3]}` : "";
}

// [rc4l] Fire held on a client until its server holds the first live actor matching (a class pattern or a test of the row) dead, or the time runs out; that actor's network id once dead, else null.
export async function fireUntilDead(shooter, server, match, { seconds = 8, exec = cap.exec, sleep = cap.sleep, now = () => Date.now() } = {}) {
  const actors = async () => (await server.rpc("world.actors", {}))?.actors || [];
  const matches = typeof match === "function" ? match : (a) => match.test(a.c);
  const target = (await actors()).find((a) => matches(a) && a.health > 0);
  if (!target) return null;
  await exec(shooter, "+attack", { quietMs: 60 });
  const until = now() + seconds * 1000;
  try {
    while (now() < until) {
      const held = (await actors()).find((a) => a.netid === target.netid);
      if (!held) return null;
      if (held.health <= 0) return held.netid;
      await sleep(200);
    }
    return null;
  } finally {
    await exec(shooter, "-attack", { quietMs: 60 });
  }
}

// [rc4l] Every connection closed and every instance stopped, clients first.
// [rc4l] An offline instance beside the set, on the next free port with the set's wads, such as one that plays a client's demo back; the set closes it with the rest.
export async function addOffline(set, { args = [], cvars = {} } = {}, deps = {}) {
  const { launch = launchInstance, connect = attach } = deps;
  set.offline = set.offline || [];
  const member = { inst: null, c: null, role: "offline" };
  set.offline.push(member);
  member.inst = await launch({ port: set.basePort + 1 + set.clients.length + set.offline.length, iwad: set.iwad, extraArgs: [...clientArgs(set), ...args], cvars: clientCvars({ cvars }) });
  member.c = await connect(member.inst);
  return member;
}

export async function closeNetplay(set, stop = stopInstance) {
  const all = [...(set.offline || []), ...set.clients].reverse().concat(set.server ? [set.server] : []);
  for (const m of all) if (m.c) m.c.close();
  for (const m of all) if (m.inst) await stop(m.inst);
}

// [rc4l] The set: a server in the map, then each client of clientRoles joined in turn (the late joiner left to the caller's addClient).
export async function launchNetplay(opts = {}, deps = {}) {
  const { launch = launchInstance, connect = attach, waitInLevel = cap.waitInLevel, stop = stopInstance, readLog = readEngineLog, portFree = udpPortFree, portWaitMs = scaled(15000), timeoutMs = scaled(60000) } = deps;
  const { iwad, map, files = [], players = 1, observers = 0, lag = "", loss = "", jitter = "", basePort = NETPLAY_BRIDGE_PORT, gamePort = NETPLAY_GAME_PORT,
    forUser = false, cvars = {}, clientCvars: perClientCvars = {}, clientExtraArgs = [], broadcast = false, cheats = true, api = "vulkan" } = opts;
  const roles = clientRoles({ players, observers });
  const lags = perClient(lag, roles.length), losses = perClient(loss, roles.length), jitters = perClient(jitter, roles.length);
  // [Doruk-Aksoy] The set keeps its clients' API, so a client added later runs on it too.
  const set = { iwad, map, files, basePort, gamePort, api, clientCvars: perClientCvars, server: null, clients: [] };
  const specs = roles.map((role, i) => ({ role, lag: lags[i], loss: losses[i], jitter: jitters[i], cvars: perClientCvars, forUser: forUser && i === 0, args: clientExtraArgs[i] || [] }));
  // [Doruk-Aksoy] Checked before any launch, since the first client connects while its server boots and would join another engine holding the port; a worker's last server may still be letting go of it, hence the wait.
  if (!(await portFreeWithin(portFree, gamePort, portWaitMs))) throw new Error(`game port ${gamePort} is held by another engine, so its clients would join that one: run on another --port`);
  let first = null;
  try {
    // [rc4l] Announcing through its cvar, so a caller's sv_broadcast 0 still turns it off.
    const inst = await launch({ port: basePort, iwad, map, extraArgs: serverArgs({ files, gamePort, broadcast, cheats }), cvars: { ...SNAP_SERVER_CVARS, ...(broadcast ? { sv_broadcast: 1 } : {}), ...cvars } });
    set.server = { inst, c: null, role: "server" };
    // [Doruk-Aksoy] The first client boots beside the server, where it waited for the server to be up; the rest still wait for the one before, so each keeps its player number.
    if (specs.length) first = await launch(clientLaunch(set, 0, specs[0]));
    set.server.c = await connect(inst);
    await waitInLevel(set.server.c, timeoutMs);
    assertGamePort(readLog(inst), gamePort);
    for (let i = 0; i < specs.length; i++) await addClient(set, { ...specs[i], booted: i === 0 ? first : null }, deps);
    return set;
  } catch (e) {
    await closeNetplay(set, stop);
    if (first && !set.clients.length) await stop(first);
    throw e;
  }
}

// [Doruk-Aksoy] Whether nothing holds UDP port on loopback, which a server's -host binds.
export function udpPortFree(port, host = "127.0.0.1") {
  return new Promise((resolve) => {
    const s = dgram.createSocket("udp4");
    s.once("error", () => { s.close(); resolve(false); });
    s.bind(port, host, () => s.close(() => resolve(true)));
  });
}

// [rc4l] Whether port frees within timeoutMs, since Windows releases a stopped engine's socket a moment after the process is gone.
export async function portFreeWithin(portFree, port, timeoutMs = 3000, wait = (ms) => new Promise((r) => setTimeout(r, ms))) {
  for (let left = timeoutMs; ; left -= 100) {
    if (await portFree(port)) return true;
    if (left <= 0) return false;
    await wait(100);
  }
}

// [rc4l] The set as the session file records it, so later commands reach each instance by port and token.
export function netplaySession(set) {
  const row = (m) => ({ role: m.role, port: m.inst.port, token: m.inst.token, pid: m.inst.pid, player: m.player ?? -1, lag: m.lag ?? 0, loss: m.loss ?? 0, jitter: m.jitter ?? 0 });
  return { gamePort: set.gamePort, map: set.map, server: row(set.server), clients: set.clients.map(row) };
}

// [rc4l] The netplay options a command line asks for: --map, --iwad, --file a,b, --players, --observers, --lag, --loss and --jitter per client, --port (the server's bridge, clients' above it), --game-port, --for-user, --cvar.
export function netplayOptionsFromFlags(flags = {}, parseCvars = () => ({})) {
  const count = (v, d) => (v === undefined ? d : Number(v));
  const opts = {
    map: flags.map || "MAP01",
    iwad: flags.iwad || undefined,
    files: flags.file ? String(flags.file).split(",").map((f) => f.trim()).filter(Boolean) : [],
    players: count(flags.players, 1),
    observers: count(flags.observers, 0),
    lag: flags.lag ?? "",
    loss: flags.loss ?? "",
    jitter: flags.jitter ?? "",
    basePort: count(flags.port, NETPLAY_BRIDGE_PORT),
    gamePort: count(flags["game-port"], gamePortFor(count(flags.port, NETPLAY_BRIDGE_PORT))),
    forUser: !!flags["for-user"],
    clientCvars: parseCvars(flags.cvar) || {},
    cvars: parseCvars(flags["server-cvar"]) || {},
  };
  const flagOf = { players: "players", observers: "observers", basePort: "port", gamePort: "game-port" };
  for (const [k, flag] of Object.entries(flagOf)) {
    if (!Number.isInteger(opts[k]) || opts[k] < 0) throw new Error(`--${flag} wants a whole number, not ${flags[flag]}`);
  }
  if (opts.players + opts.observers < 1) throw new Error("a netplay set needs at least one client (--players or --observers)");
  return opts;
}

// [rc4l] Where netplay records the running set for netdiff, netcap and netplay --quit.
export const NETPLAY_SESSION_FILE = new URL("../.netplay-session.json", import.meta.url);

export function writeNetplaySession(session, file = NETPLAY_SESSION_FILE, write = fs.writeFileSync) {
  write(file, JSON.stringify(session, null, 2));
}

// [rc4l] The running set's record, or a throw naming the command that makes one.
export function readNetplaySession(file = NETPLAY_SESSION_FILE, read = fs.readFileSync) {
  try {
    return JSON.parse(read(file, "utf8"));
  } catch {
    throw new Error("no netplay set is running (start one with fuactl netplay)");
  }
}
