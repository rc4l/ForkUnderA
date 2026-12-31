// [Doruk-Aksoy] What a player's leave script saves, and one account on one server at a time (features/account-sessions): each config starts servers on a database file of its own with clients whose identity keys it writes itself, so two servers share a key as one host's do and two clients can hold copies of one key.
// [Doruk-Aksoy] Configs: lastleave (the last player's leave saves and the server goes idle, or stops at once with sv_fua_emptytics 0), handover (from one server straight to the other, a copied key refused, a hung server still counted, a killed one not), race (both servers asked at once, then the killed winner started again), crash (a killed client back at once, and a copied key while the first plays), restart (a client whose engine restarts onto other files as it joins keeps its account).
//
// usage:  node scenarios/netdbsessions.mjs [port] [--config lastleave,handover,race,crash,restart]
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { DatabaseSync } from "node:sqlite";
import { fileURLToPath } from "node:url";
import { pk3 } from "../src/udmf.mjs";
import { killInstance, launchInstance, stopInstance, enginePid } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { clientLaunch, clientPlaying, gamePortFor, joinGame, readEngineLog, serverArgs, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { setSuspended } from "../src/suspend.mjs";
import { assertLaunchMode, runScenarioIfMain, runPool, FREEDOOM2 } from "../src/template.mjs";
import { scaled } from "../src/timeouts.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const FIXTURE = fileURLToPath(new URL("../fixtures/dbsess/dbsess.o", import.meta.url));
const { sleep } = cap;
const COMMIT_SCRIPT = 961;
// [Doruk-Aksoy] Bridge ports one config takes: two servers and three clients.
const PORTS_PER_CONFIG = 5;

export function buildDbSessPk3() {
  return pk3([{ name: "acs/dbsess.o", data: fs.readFileSync(FIXTURE) }, { name: "LOADACS.txt", data: "dbsess\n" }]);
}

export const newSeed = () => crypto.randomBytes(32).toString("hex");

// [Doruk-Aksoy] A user folder holding one identity key, "server" or "client", as the engine writes it (zx_identity.cpp).
export function writeProfile(dir, who, seed = newSeed()) {
  fs.mkdirSync(path.join(dir, "identity"), { recursive: true });
  fs.writeFileSync(path.join(dir, "identity", `${who}-account-auth.key`), `# ForkUnderA identity, version 1\nseed = ${seed}\n`);
  return dir;
}

// [Doruk-Aksoy] Every "SES enter" of a server's log: who came in and what they found saved.
export function entersIn(log) {
  return [...String(log).matchAll(/SES enter player=(\d+) account=(\S*) saved=(-?\d+)/g)].map((m) => ({ player: Number(m[1]), account: m[2], saved: Number(m[3]) }));
}

// [Doruk-Aksoy] The errors a server's log holds from opening its database file, such as a table another server's lock kept it from making.
export function openFaultsIn(log) {
  return String(log).split(/\r?\n/).filter((line) => /^Error: .*(database is locked|no such table)/.test(line));
}

// [Doruk-Aksoy] What a client's log says of a join it did not get as asked: refused for playing elsewhere, moved to a spare account, or null.
export function refusalIn(log) {
  if (/still playing on another server that shares its saves/.test(log)) return "elsewhere";
  if (/Joining on a new one instead/.test(log)) return "spare";
  return null;
}

// [Doruk-Aksoy] The player's saved number as another process reads it from the file, 0 when it has none.
export function savedIn(file, account) {
  const db = new DatabaseSync(file, { readOnly: true });
  try {
    return Number(db.prepare("SELECT Value FROM Zandronum WHERE Namespace='ses' AND KeyName=?").get(String(account))?.Value ?? 0);
  } finally { db.close(); }
}

// [Doruk-Aksoy] One config's engines, all stopped at its end, a held one let go first.
class Machine {
  constructor(pk3Path, port, dir, api = "vulkan", limit = 0) {
    Object.assign(this, { pk3Path, port, dir, api, limit, file: path.join(dir, "shared.db").replace(/\\/g, "/"), all: [] });
    this.serverDir = writeProfile(path.join(dir, "host"), "server");
  }

  async server(name, cvars = {}) {
    const port = this.port + (name === "B" ? 1 : 0), gamePort = gamePortFor(port);
    const inst = await launchInstance({ port, iwad: FREEDOOM2, map: "MAP01", userDir: this.serverDir, extraArgs: serverArgs({ files: [this.pk3Path], gamePort }),
      cvars: { ...SNAP_SERVER_CVARS, sv_nomonsters: 1, sv_maxclientsperip: this.limit, ...cvars, databasefile: this.file } });
    const s = { name, inst, gamePort, held: false };
    this.all.push(s);
    s.c = await attach(inst);
    await cap.waitInLevel(s.c, scaled(60000));
    return s;
  }

  // [Doruk-Aksoy] Client 1, 2 or 3 at its title screen, its user folder named for it (or for another it continues) and holding the key it is given, or the one an earlier launch left there.
  // [Doruk-Aksoy] It starts without the stock lights and brightmaps unless extras is true, since dropping them for a join restarts the engine.
  async client(number, seed = null, { folder = number, extras = false } = {}) {
    const userDir = path.join(this.dir, `client${folder}`);
    if (seed) writeProfile(userDir, "client", seed);
    const set = { iwad: FREEDOOM2, files: [this.pk3Path], basePort: this.port, gamePort: 0, api: this.api };
    const inst = await launchInstance(clientLaunch(set, number, { via: "console", userDir, startCvars: { autoloadlights: extras, autoloadbrightmaps: extras } }));
    const cl = { inst, player: -1 };
    this.all.push(cl);
    cl.c = await attach(inst);
    await assertLaunchMode(cl.c, `client ${number}`, this.api, "client");
    return cl;
  }

  async kill(m) {
    m.c.close();
    await killInstance(m.inst);
    this.all = this.all.filter((x) => x !== m);
  }

  hold(m, on) {
    setSuspended(enginePid(m.inst), on);
    m.held = on;
  }

  async close() {
    for (const m of this.all) if (m.held) this.hold(m, false);
    for (const m of this.all) m.c?.close();
    await Promise.all(this.all.map((m) => stopInstance(m.inst)));
  }
}

const stateOf = async (m) => (await m.c.rpc("net.state", {}).catch(() => null)) || {};
const levelTime = async (s) => Number((await s.c.rpc("sim.tic", {})).leveltime);
const playsOn = async (server, cl) => clientPlaying(await stateOf(server), cl.player);
const leave = (cl) => cap.send(cl.c, "disconnect");
const told = (r) => `${r.how} after ${(r.ms / 1000).toFixed(1)} s${r.account === undefined ? "" : `, ${r.account || "no account"} saved=${r.saved}`}`;

// [Doruk-Aksoy] Whether server holds the client connected on the account the client is told it has, which a client still on another server is not.
async function connectedTo(cl, server) {
  const mine = await stateOf(cl);
  if (mine.connection !== "active" || !(await cl.c.rpc("sim.tic").catch(() => ({}))).inlevel) return false;
  return ((await stateOf(server)).clients || []).some((row) => row.player === mine.consoleplayer && row.account === mine.account);
}

// [Doruk-Aksoy] Types connect on a client and follows it until it plays or is refused: how it ended, the time until it was connected and what it found saved.
async function join(cl, server, timeoutMs = scaled(30000)) {
  const from = readEngineLog(cl.inst).length, entered = entersIn(readEngineLog(server.inst)).length;
  const refusal = () => refusalIn(readEngineLog(cl.inst).slice(from));
  const started = Date.now(), ms = () => Date.now() - started;
  await cap.send(cl.c, `connect 127.0.0.1:${server.gamePort}`);
  while (!(await connectedTo(cl, server))) {
    if (refusal() === "elsewhere") return { how: "elsewhere", ms: ms() };
    if (ms() > timeoutMs) return { how: refusal() || "nothing", ms: ms() };
    await sleep(50);
  }
  const took = ms();
  const { joined } = await joinGame(cl, server.c, { timeoutMs });
  if (!joined) return { how: "nothing", ms: took };
  let enter;
  for (let left = 40; !(enter = entersIn(readEngineLog(server.inst))[entered]) && left > 0; left--) await sleep(100);
  return { how: refusal() || "joined", ms: took, ...enter };
}

export const CASES = {
  async lastleave(m, check) {
    const [a, cl] = await Promise.all([m.server("A"), m.client(1, newSeed())]);
    const empty = await levelTime(a);
    await sleep(1000);
    const later = await levelTime(a);
    check("a server nobody joined yet stands still", later === empty, `${later - empty} tics in a second`);
    const first = await join(cl, a);
    check("the player joins and finds nothing saved", first.how === "joined" && first.saved === 0, told(first));
    await leave(cl);
    await sleep(3000);
    const idle = await levelTime(a);
    await sleep(1000);
    const still = await levelTime(a);
    check("the server is idle again soon after the last player left", still === idle, `${still - idle} tics in a second`);
    await m.kill(a);
    const restarted = await m.server("A", { sv_fua_emptytics: 0 });
    const kept = savedIn(m.file, first.account);
    check("the killed server's file holds what the last player's leave script wrote", kept === 1, String(kept));
    const again = await join(cl, restarted);
    check("and the player finds it on the server started again", again.how === "joined" && again.saved === 1, told(again));
    await leave(cl);
    await sleep(2500);
    const off = savedIn(m.file, first.account);
    check("with sv_fua_emptytics 0 the leave script stops where it was, as in Zandronum", off === 1, String(off));
    // [Doruk-Aksoy] Asking for the account must not show in the time a join takes.
    await cap.exec(restarted.c, "fua_db_sessions 0");
    const plain = await join(cl, restarted);
    check("asking for the account does not slow a join", plain.how === "joined" && again.ms - plain.ms < 1000, `${again.ms} ms with it, ${plain.ms} ms without`);
  },

  async handover(m, check) {
    const seed = newSeed();
    const [a, b, one, copy] = await Promise.all([m.server("A"), m.server("B"), m.client(1, seed), m.client(2, seed)]);
    const first = await join(one, a);
    check("the player joins A", first.how === "joined" && first.saved === 0, told(first));
    const status = await cap.exec(a.c, "fua_db_status", { quietMs: 400 });
    check("fua_db_status names the account A holds", /Accounts on this server: (?!none)\S+/.test(status), (status.match(/Accounts on[^\r\n]*/) || ["no such line"])[0]);
    const moved = await join(one, b);
    check("leaving A for B at once, the player finds on B what A saved as they left", moved.how === "joined" && moved.saved === 1 && moved.account === first.account, told(moved));
    const denied = await join(copy, a);
    check("a copied key is refused on A while the player is on B, on no spare account", denied.how === "elsewhere", told(denied));
    check("and the player on B plays on", await playsOn(b, one));
    await cap.exec(b.c, `puke ${COMMIT_SCRIPT}`, { quietMs: 400 });
    m.hold(b, true);
    const hung = await join(copy, a);
    check("a server that hangs still has its players", hung.how === "elsewhere", told(hung));
    m.hold(b, false);
    await sleep(500);
    await m.kill(b);
    const taken = await join(copy, a);
    check("once B is killed the account is free, with everything B committed", taken.how === "joined" && taken.saved === 11, told(taken));
  },

  async race(m, check) {
    const seed = newSeed();
    const [a, b, one, two] = await Promise.all([m.server("A"), m.server("B"), m.client(1, seed), m.client(2, seed)]);
    const faults = [a, b].flatMap((s) => openFaultsIn(readEngineLog(s.inst)).map((line) => `${s.name}: ${line}`));
    check("two servers started together on a new file open it without an error", !faults.length, faults.join("; "));
    const both = await Promise.all([join(one, a), join(two, b)]);
    check("of two servers asked at once exactly one takes the player", both.map((r) => r.how).sort().join() === "elsewhere,joined", both.map(told).join("; "));
    const won = both[0].how === "joined" ? { server: a, cl: one } : { server: b, cl: two };
    await cap.exec(won.server.c, `puke ${COMMIT_SCRIPT}`, { quietMs: 400 });
    await m.kill(won.server);
    const again = await join(won.cl, await m.server(won.server.name));
    check("the killed server started again takes its player straight away", again.how === "joined" && again.saved === 10, told(again));
  },

  async crash(m, check) {
    const seed = newSeed();
    const [a, one, copy] = await Promise.all([m.server("A"), m.client(1, seed), m.client(2, seed)]);
    const first = await join(one, a);
    check("the player joins", first.how === "joined" && first.saved === 0, told(first));
    await m.kill(one);
    const killed = Date.now();
    // [Doruk-Aksoy] From another port, since a server has always replaced a connection from the very same address.
    const back = await m.client(3, null, { folder: 1 });
    const again = await join(back, a);
    check("a killed client is back on its account with what its leave script saved", again.how === "joined" && again.account === first.account && again.saved === 1,
      `${told(again)}, ${((Date.now() - killed) / 1000).toFixed(1)} s after the kill`);
    const other = await join(copy, a);
    check("a copied key does not take the account of a player still there", other.how === "spare" && other.account !== first.account, told(other));
    check("and that player plays on", await playsOn(a, back));
  },

  async restart(m, check) {
    const seed = newSeed();
    const [a, plain, stock] = await Promise.all([m.server("A"), m.client(1, seed), m.client(2, seed, { extras: true })]);
    const first = await join(plain, a);
    check("the player joins without a restart", first.how === "joined" && first.saved === 0, told(first));
    await leave(plain);
    await sleep(2500);
    const restarts = () => readEngineLog(stock.inst).split("restarting onto the new WAD set").length - 1;
    const again = await join(stock, a);
    check("a game opened offline, which restarts as it joins, is on the same account", again.how === "joined" && restarts() > 0 && again.account === first.account && again.saved === 1, `${told(again)}, ${restarts()} restarts`);
    await leave(stock);
    await sleep(2500);
    const before = restarts();
    // [Doruk-Aksoy] Dropped and loaded again, since the engine does not restart onto the set it has.
    for (const files of ["", ` "${m.pk3Path.replace(/\\/g, "/")}"`]) {
      await cap.send(stock.c, `wad_reload -${files}`);
      await sleep(4000);
    }
    const third = await join(stock, a);
    check("and still is once its files were reloaded", third.how === "joined" && restarts() >= before + 2 && third.account === first.account && third.saved === 2, `${told(third)}, ${restarts()} restarts`);
  },
};

// [Doruk-Aksoy] Two run with one client per address, as DnD's servers do, which must change nothing here; netjoinadmission has the crashes at that limit.
export const CONFIGS = Object.keys(CASES).map((name) => ({ name, limit: name === "handover" || name === "restart" ? 1 : 0 }));

export async function compareNetDbSessions({ configs = CONFIGS, port }) {
  const dir = tempDir("fua-netdbsessions-");
  const pk3Path = path.join(dir, "dbsess.pk3");
  fs.writeFileSync(pk3Path, buildDbSessPk3());
  // [Doruk-Aksoy] Two configs at a time, the longest first, each on ports and a file of its own.
  const results = await runPool(configs, 2, async ({ name, api, limit }, worker) => {
    const lines = [];
    const check = (what, ok, detail = "") => lines.push(`${ok ? "PASS" : "FAIL"}  ${name}: ${what}${detail ? `  (${detail})` : ""}`);
    const own = path.join(dir, name);
    fs.mkdirSync(own);
    const m = new Machine(pk3Path, port + PORTS_PER_CONFIG * worker, own, api, limit);
    try { await CASES[name](m, check); } catch (e) { check("ran to its end", false, e.message); } finally { await m.close(); }
    return lines;
  }, { cost: ({ name }) => (name === "handover" ? 1 : 0) });
  const lines = results.flat();
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}
compareNetDbSessions.netgame = true;

runScenarioIfMain(import.meta.url, () => ({ name: "netdbsessions", port: 7880, configs: CONFIGS }), compareNetDbSessions);
