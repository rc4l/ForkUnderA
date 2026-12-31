// [Doruk-Aksoy] Who a server takes in (features/join-admission): a crashed player back past sv_maxclientsperip, and no slot for an address that never answered. Raw requests come from many 127.x.y.z addresses and real clients join through relays, so the server sees each at an address the scenario picks.
// [Doruk-Aksoy] Configs: rejoin (a killed client back from another port and from the same one), hang (one that recovers while its copy waits, and a second account refused), early (the same within 5 seconds of silence, where a joiner waits), expire (an extra that proves nothing), loss (lost and repeated packets at the limit), flood (no cookie, bad cookies, forged packets), full (every slot held by connections that prove nothing), refuse (version, password, ban, a short packet).
//
// usage:  node scenarios/netjoinadmission.mjs [port] [--config rejoin,hang,early,expire,loss,flood,full,refuse]
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { launchInstance, stopInstance, enginePid } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { clientLaunch, clientPlaying, gamePortFor, joinGame, readEngineLog, serverArgs, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { RawClient, Relay, buildRequest, readAnswer } from "../src/rawclient.mjs";
import { setSuspended } from "../src/suspend.mjs";
import { runScenarioIfMain, runPool, FREEDOOM2 } from "../src/template.mjs";
import { scaled } from "../src/timeouts.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { buildDbSessPk3, entersIn, newSeed, refusalIn, writeProfile } from "./netdbsessions.mjs";

const { sleep } = cap;
// [Doruk-Aksoy] Bridge ports one config takes: a server and three clients.
const PORTS_PER_CONFIG = 4;
export const SLOTS = 64;
export const MAYBE_GONE_MS = 2000, GONE_MS = 5000, PROVE_MS = 10000;
// [Doruk-Aksoy] The raw clients and the relays read Huffman and plain packets only.
const NO_ZSTD = { net_zstd_threshold: 100000 };
// [Doruk-Aksoy] CLCC_ATTEMPTAUTHENTICATION, the packet with a client's proof.
const PROOF = 1;

// [Doruk-Aksoy] The n-th loopback address for a sender of its own, never one in 127.0.
export const loopback = (n) => `127.${1 + (n >> 14)}.${(n >> 7) & 127}.${1 + (n & 127)}`;

// [Doruk-Aksoy] A request like the template with a nonce and key of its own, as another client would send.
export const freshRequest = (template) => ({ ...template, cookie: null, nonce: crypto.randomBytes(16), ephemeral: crypto.randomBytes(32) });

// [Doruk-Aksoy] How often a server took a request in, which it logs as "Connect (vX): address".
export const slotsTaken = (log) => (String(log).match(/Connect \(v[^\r\n]*\): \d/g) || []).length;

export const leavesIn = (log) => (String(log).match(/SES leave account=/g) || []).length;

export function whyRefused(log) {
  if (/Too many connections from your IP/.test(log)) return "toomany";
  if (/Server is full/.test(log)) return "full";
  return refusalIn(log);
}

// [Doruk-Aksoy] How many tics a game was off 35 a second at worst, each sample's count standing for some moment between its asking and its answer.
export function offPace(samples) {
  const [first] = samples;
  return Math.max(...samples.slice(1).map((s) => {
    const least = (s.asked - first.answered) * 0.035, most = (s.answered - first.asked) * 0.035, gained = s.tic - first.tic;
    return Math.max(least - gained, gained - most, 0);
  }));
}

class Net {
  constructor(pk3Path, port, dir) {
    Object.assign(this, { pk3Path, port, dir, gamePort: gamePortFor(port), engines: [], sockets: [] });
    this.serverDir = writeProfile(path.join(dir, "host"), "server");
  }

  async server(cvars = {}) {
    const own = (name) => path.join(this.dir, name).replace(/\\/g, "/");
    const inst = await launchInstance({ port: this.port, iwad: FREEDOOM2, map: "MAP01", userDir: this.serverDir, extraArgs: serverArgs({ files: [this.pk3Path], gamePort: this.gamePort }),
      cvars: { ...SNAP_SERVER_CVARS, sv_nomonsters: 1, databasefile: own("own.db"), sv_banfile: own("bans.txt"),
        ...NO_ZSTD } });
    const s = this.s = { inst };
    this.engines.push(s);
    s.c = await attach(inst);
    await cap.waitInLevel(s.c, scaled(60000));
    for (const [name, value] of Object.entries(cvars)) await cap.exec(s.c, `${name} ${value}`);
    return s;
  }

  // [Doruk-Aksoy] A client at its title screen, with the key of seed or the one its folder kept.
  async client(slot, seed = null) {
    const userDir = path.join(this.dir, `client${slot}`);
    if (seed) writeProfile(userDir, "client", seed);
    const set = { iwad: FREEDOOM2, files: [this.pk3Path], basePort: this.port, gamePort: 0, api: "vulkan" };
    const inst = await launchInstance(clientLaunch(set, slot, { via: "console", userDir, startCvars: { ...NO_ZSTD, autoloadlights: false, autoloadbrightmaps: false } }));
    const cl = { inst, player: -1, held: false };
    this.engines.push(cl);
    cl.c = await attach(inst);
    return cl;
  }

  async relay(host) { const r = await Relay.open(this.gamePort, host); this.sockets.push(r); return r; }
  async raw(host) { const r = await RawClient.open(this.gamePort, host); this.sockets.push(r); return r; }

  async kill(cl) {
    cl.c.close();
    await stopInstance(cl.inst, 4000, { signal: "SIGKILL" });
    this.engines = this.engines.filter((x) => x !== cl);
  }

  hold(cl, on) { setSuspended(enginePid(cl.inst), on); cl.held = on; }
  log() { return readEngineLog(this.s.inst); }
  async state(m) { return (await m.c.rpc("net.state", {}).catch(() => null)) || {}; }
  async plays(cl) { return clientPlaying(await this.state(this.s), cl.player); }

  // [Doruk-Aksoy] Types connect and follows the client until it plays (then what its enter script found) or is refused.
  async join(cl, relay, timeoutMs = scaled(20000)) {
    const from = readEngineLog(cl.inst).length, entered = entersIn(this.log()).length, started = Date.now();
    const since = () => readEngineLog(cl.inst).slice(from);
    const result = (how, more = {}) => ({ how, ms: Date.now() - started, spare: refusalIn(since()) === "spare", ...more });
    await cap.send(cl.c, `connect ${relay.address}`);
    while ((await this.state(cl)).connection !== "active") {
      const why = whyRefused(since());
      if (why && why !== "spare") return result(why);
      if (Date.now() - started > timeoutMs) return result(why || "nothing");
      await sleep(50);
    }
    const ms = Date.now() - started;
    const { joined } = await joinGame(cl, this.s.c, { timeoutMs });
    let enter;
    for (let left = 40; !(enter = entersIn(this.log())[entered]) && left > 0; left--) await sleep(100);
    return result(joined ? "joined" : "nothing", { ms, ...enter });
  }

  // [Doruk-Aksoy] A copy of held's key joins, its proof kept back until held is let go and heard again.
  async recoverDuring(held, copy) {
    const relay = await this.relay(HOME);
    let release, proving;
    const seen = new Promise((r) => { proving = r; });
    const gate = new Promise((r) => { release = r; });
    relay.toServer = (data) => { if (data[0] !== PROOF) return 1; proving(); return gate.then(() => 1); };
    const joining = this.join(copy, relay, scaled(30000));
    const waits = await Promise.race([seen.then(() => true), sleep(scaled(18000)).then(() => false)]);
    this.hold(held, false);
    await sleep(1500);
    release();
    return { waits, refused: await joining };
  }

  async close() {
    for (const m of this.engines) if (m.held) this.hold(m, false);
    for (const s of this.sockets) s.close();
    for (const m of this.engines) m.c?.close();
    await Promise.all(this.engines.map((m) => stopInstance(m.inst)));
  }
}

const told = (r) => `${r.how} after ${(r.ms / 1000).toFixed(1)} s${r.account === undefined ? "" : `, ${r.account} saved=${r.saved}`}`;
const said = (a) => (a ? `${a.kind}${a.error ? ` ${a.error}` : ""}` : "nothing");
const until = (at) => sleep(Math.max(0, at - Date.now()));
const HOME = "127.0.0.2";

export const CASES = {
  async rejoin(n, check) {
    const [, one, other] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, newSeed()), n.client(1, newSeed())]);
    const relay = await n.relay(HOME);
    const first = await n.join(one, relay);
    check("the player joins", first.how === "joined" && first.saved === 0, told(first));
    const second = await n.join(other, await n.relay(HOME));
    check("a second client is refused while the first plays", second.how === "toomany", told(second));

    await n.kill(one);
    const killed = Date.now();
    // [Doruk-Aksoy] Requests in the dead player's name must neither drop them nor count as a sign of life.
    const forging = setInterval(() => relay.inject(buildRequest(freshRequest(relay.request))), 200);
    const back = await n.client(0);
    await until(killed + GONE_MS + 500);
    clearInterval(forging);
    check("forged requests did not drop the silent player", leavesIn(n.log()) === 0);
    const elsewhere = await n.relay(HOME);
    const again = await n.join(back, elsewhere);
    check("the killed client is back from another port, its leave saved once before", again.how === "joined" && again.account === first.account && again.saved === 1 && leavesIn(n.log()) === 1,
      `${told(again)}, ${((Date.now() - killed) / 1000).toFixed(1)} s after the kill`);
    check("with one body", ((await n.state(n.s)).clients || []).length === 1);

    await n.kill(back);
    const third = await n.join(await n.client(0), elsewhere);
    check("and from the same port", third.how === "joined" && third.account === first.account && third.saved === 2 && leavesIn(n.log()) === 2, told(third));
  },

  async hang(n, check) {
    const seed = newSeed();
    const [, one, copy, other] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, seed), n.client(1, seed), n.client(2, newSeed())]);
    const first = await n.join(one, await n.relay(HOME));
    n.hold(one, true);
    await sleep(GONE_MS + 1000);
    const stranger = await n.join(other, await n.relay(HOME));
    check("a second account is refused though the first is silent", stranger.how === "toomany" && !stranger.spare, told(stranger));
    const { waits, refused } = await n.recoverDuring(one, copy);
    check("the copy is let as far as its proof", waits);
    check("the player who recovered stays and the copy is refused", refused.how !== "joined" && refused.spare && await n.plays(one), told(refused));
    check("nobody left", leavesIn(n.log()) === 0);
    await n.kill(one);
    const killed = Date.now(), back = await n.client(0);
    await until(killed + GONE_MS + 500);
    const returned = await n.join(back, await n.relay(HOME));
    check("and once killed the player can still come back", returned.how === "joined" && returned.account === first.account && returned.saved === 1, told(returned));
  },

  async early(n, check) {
    const seed = newSeed();
    const [, one, copy, other] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, seed), n.client(1, seed), n.client(2, newSeed())]);
    const first = await n.join(one, await n.relay(HOME));
    n.hold(one, true);
    await sleep(MAYBE_GONE_MS + 500);
    const { waits, refused } = await n.recoverDuring(one, copy);
    check("a player who lags for 3 seconds stays, and their copy is refused as at any limit, on its own account", waits && refused.how === "toomany" && !refused.spare && await n.plays(one), told(refused));
    check("nobody left", leavesIn(n.log()) === 0);
    n.hold(one, true);
    const silent = Date.now();
    await sleep(MAYBE_GONE_MS + 500);
    const stranger = await n.join(other, await n.relay(HOME));
    check("a second account is refused", stranger.how === "toomany" && !stranger.spare, told(stranger));
    const back = await n.join(copy, await n.relay(HOME)), after = Date.now() - silent;
    check("and does not keep the silent player's own from waiting and getting in once they are gone", back.how === "joined" && back.account === first.account && back.saved === 1 && after > GONE_MS - 500 && after < GONE_MS + 3500,
      `${told(back)}, ${(after / 1000).toFixed(1)} s after the last sign of life`);
    check("with one body, its leave run once", ((await n.state(n.s)).clients || []).length === 1 && leavesIn(n.log()) === 1);
  },

  async expire(n, check) {
    const [, one] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, newSeed())]);
    const relay = await n.relay(HOME);
    const first = await n.join(one, relay);
    await n.kill(one);
    const killed = Date.now(), back = await n.client(0);
    await until(killed + GONE_MS + 500);
    const raw = await n.raw(HOME), request = freshRequest(relay.request);
    const opened = await raw.connect(request), at = Date.now();
    check("a silent player's address opens an extra", opened?.kind === "slot", said(opened));
    const next = await (await n.raw(HOME)).connect(freshRequest(relay.request));
    check("and only one", next?.error === "TOOMANYCONNECTIONSFROMIP", said(next));
    let end = null;
    while (!end && Date.now() - at < PROVE_MS + 3000) {
      const from = raw.answers.length;
      raw.send(buildRequest({ ...request, cookie: raw.cookie }));
      await sleep(500);
      end = raw.answers.slice(from).find((a) => a.kind === "error") || null;
    }
    const ms = Date.now() - at;
    check("which ends after 10 seconds however often it asks", end?.error === "TOOMANYCONNECTIONSFROMIP" && ms > PROVE_MS - 1000 && ms < PROVE_MS + 1500, `${said(end)} after ${(ms / 1000).toFixed(1)} s`);
    const again = await n.join(back, await n.relay(HOME));
    check("and the player's next try works at once", again.how === "joined" && again.account === first.account && again.ms < 5000, told(again));
  },

  async loss(n, check) {
    const [, one, two] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, newSeed()), n.client(1, newSeed())]);
    const lossy = await n.relay(HOME), twice = await n.relay("127.0.0.3");
    const came = { cookie: 0, slot: 0 };
    // [Doruk-Aksoy] The first cookie and the first challenge are lost.
    lossy.toClient = (data) => { const { kind } = readAnswer(data); return kind in came && came[kind]++ === 0 ? 0 : 1; };
    twice.toServer = twice.toClient = () => 2;
    const [a, b] = await Promise.all([n.join(one, lossy, scaled(30000)), n.join(two, twice, scaled(30000))]);
    check("a joiner whose first answers are lost gets in at the limit", a.how === "joined" && came.slot > 1, `${told(a)}, ${came.cookie} cookies, ${came.slot} challenges`);
    check("and one whose every packet comes twice", b.how === "joined", told(b));
  },

  async flood(n, check) {
    const [, one, two] = await Promise.all([n.server(), n.client(0, newSeed()), n.client(1, newSeed())]);
    const relay = await n.relay(HOME);
    await n.join(one, relay);
    const template = relay.request, samples = [];
    const sample = async () => { const asked = Date.now(), { gametic } = await n.s.c.rpc("net.state", {}); samples.push({ asked, answered: Date.now(), tic: Number(gametic) }); };
    const taken = slotsTaken(n.log());

    // [Doruk-Aksoy] First, since this cookie must be over 20 seconds old when it is asked with at the end.
    const stale = await n.raw(loopback(9000)), staleRequest = freshRequest(template), asked = buildRequest(staleRequest).length + 1;
    const old = await stale.ask(buildRequest(staleRequest)), oldAt = Date.now();
    check("an address's first request is answered with a cookie, smaller than itself", old?.kind === "cookie" && old.size < asked, `${said(old)}, ${old?.size} bytes for ${asked}`);

    const senders = await Promise.all(Array.from({ length: 1000 }, (_, i) => n.raw(loopback(i))));
    await sample();
    const joining = n.join(two, await n.relay("127.0.0.3"));
    for (let round = 0; round < 10; round++) {
      for (const s of senders) s.send(buildRequest(freshRequest(template)));
      await Promise.all([sample(), sleep(250)]);
    }
    const joined = await joining;
    await sample();
    const off = offPace(samples), slowest = Math.max(...samples.map((s) => s.answered - s.asked));
    const answers = senders.flatMap((s) => s.answers), cookies = answers.filter((a) => a.kind === "cookie").length;
    const slots = slotsTaken(n.log()) - taken - 1;
    check("10,000 requests without a cookie take no slot and get nothing but cookies", slots === 0 && cookies > 5000 && answers.length === cookies, `${slots} slots, ${cookies} cookies, ${answers.length - cookies} other answers`);
    check("a player joins meanwhile", joined.how === "joined", told(joined));
    check("and the game keeps its pace", off < 4, `${off.toFixed(1)} tics off at worst, the slowest answer ${slowest} ms`);

    const [a, b, samePlace] = [await n.raw(loopback(9001)), await n.raw(loopback(9002)), await n.raw(loopback(9001))];
    const request = freshRequest(template), { cookie } = await a.ask(buildRequest(request));
    const changed = Buffer.from(cookie);
    changed[15] ^= 1;
    for (const [what, who, sent] of [["from another address", b, { ...request, cookie }], ["from another port", samePlace, { ...request, cookie }], ["with one bit changed", a, { ...request, cookie: changed }], ["for another nonce", a, { ...freshRequest(template), cookie }]]) {
      const answer = await who.ask(buildRequest(sent));
      check(`a cookie ${what} is worth nothing`, answer?.kind === "cookie", said(answer));
    }

    relay.inject(buildRequest(freshRequest(template)));
    relay.inject(buildRequest({ ...freshRequest(template), version: "0.0" }));
    relay.inject(buildRequest(freshRequest(template)).subarray(0, 40));
    await sleep(500);
    check("forged requests from a player's address leave them playing", await n.plays(one) && leavesIn(n.log()) === 0);

    // [Doruk-Aksoy] More addresses than the 512 a server can ignore at once, the next joiner's own among them.
    const noise = await n.raw("127.0.0.4");
    for (const s of [noise, ...senders]) s.send(Buffer.from([250, 1, 2, 3]));
    await sleep(500);
    const after = await noise.connect(freshRequest(template));
    check("packets of no known kind from 1,001 addresses shut nobody out", after?.kind === "slot", said(after));

    await until(oldAt + 20500);
    const expired = await stale.ask(buildRequest({ ...staleRequest, cookie: old.cookie }));
    check("an expired cookie only gets a new one", expired?.kind === "cookie" && !expired.cookie.equals(old.cookie), said(expired));
    const renewed = await stale.ask(buildRequest({ ...staleRequest, cookie: expired?.cookie }));
    check("which works", renewed?.kind === "slot", said(renewed));
  },

  async full(n, check) {
    const [, one, two] = await Promise.all([n.server({ sv_maxclientsperip: 1 }), n.client(0, newSeed()), n.client(1, newSeed())]);
    const relay = await n.relay(HOME);
    await n.join(one, relay);
    n.hold(one, true);
    await sleep(GONE_MS + 500);
    const open = async (host) => { const r = await n.raw(host); return { r, answer: await r.connect(freshRequest(relay.request)) }; };
    const extra = await open(HOME);
    const fakes = await Promise.all(Array.from({ length: SLOTS - 2 }, (_, i) => open(loopback(i))));
    const filled = Date.now(), held = fakes.filter((f) => f.answer?.kind === "slot").length;
    check("a silent player, an extra and 62 that prove nothing hold every slot", extra.answer?.kind === "slot" && held === SLOTS - 2, `the extra: ${said(extra.answer)}, ${held} others`);
    const from = extra.r.answers.length;
    const normal = await open(loopback(500));
    const gone = await extra.r.next(from, 500);
    check("a normal joiner gets the extra's slot at once", normal.answer?.kind === "slot" && gone?.error === "SERVERISFULL", `${said(normal.answer)}, the extra: ${said(gone)}`);
    const none = await open(loopback(501));
    check("the next is told the server is full while the rest have time left", none.answer?.error === "SERVERISFULL", said(none.answer));
    n.hold(one, false);
    await until(filled + PROVE_MS + 500);
    const joined = await n.join(two, await n.relay("127.0.0.3"));
    check("after 10 seconds a player gets in", joined.how === "joined", told(joined));
    check("and the one playing plays on", await n.plays(one));
  },

  async refuse(n, check) {
    const [, one] = await Promise.all([n.server(), n.client(0, newSeed())]);
    const relay = await n.relay(HOME);
    await n.join(one, relay);
    const taken = slotsTaken(n.log()), template = relay.request, wrong = await n.raw(loopback(1));
    const version = await wrong.ask(buildRequest({ ...freshRequest(template), version: "3.2.1" }));
    check("another version is told this one's", version?.error === "WRONGVERSION" && version.text === template.version, `${said(version)} "${version?.text}"`);
    const build = await wrong.ask(buildRequest({ ...freshRequest(template), revision: Buffer.alloc(4) }));
    check("and another build", build?.error === "WRONGPROTOCOLVERSION" && build.text.length > 0, `${said(build)} "${build?.text}"`);
    check("without a slot", slotsTaken(n.log()) === taken);
    const short = await wrong.ask(Buffer.from([0]), 500);
    check("a packet shorter than its answer gets none", short === null, said(short));
    const right = await wrong.connect(freshRequest(template));
    check("nor is the address ignored for it", right?.kind === "slot", said(right));

    await cap.exec(n.s.c, "sv_password secret");
    await cap.exec(n.s.c, "sv_forcepassword 1");
    const locked = await n.raw(loopback(2)), keyed = await n.raw(loopback(3));
    const without = await locked.connect(freshRequest(template));
    check("a wrong password is refused", without?.error === "WRONGPASSWORD", said(without));
    const ignored = await locked.connect(freshRequest(template), 700);
    check("and its address ignored for a while", ignored === null, said(ignored));
    const withIt = await keyed.connect({ ...freshRequest(template), password: "secret" });
    check("the right one is taken", withIt?.kind === "slot", said(withIt));
    await cap.exec(n.s.c, "sv_forcepassword 0");
    await cap.exec(n.s.c, `addban ${loopback(4)} perm`);
    const banned = await (await n.raw(loopback(4))).connect(freshRequest(template));
    check("a banned address is told so", banned?.error === "BANNED", said(banned));
    check("and the player there all along plays on", await n.plays(one));
  },
};

export const CONFIGS = Object.keys(CASES).map((name) => ({ name }));

export async function compareNetJoinAdmission({ configs = CONFIGS, port }) {
  const dir = tempDir("fua-netjoinadmission-");
  const pk3Path = path.join(dir, "dbsess.pk3");
  fs.writeFileSync(pk3Path, buildDbSessPk3());
  // [Doruk-Aksoy] Three configs at a time, the longest first, each on ports of its own.
  const results = await runPool(configs, 3, async ({ name }, worker) => {
    const lines = [];
    const check = (what, ok, detail = "") => lines.push(`${ok ? "PASS" : "FAIL"}  ${name}: ${what}${detail ? `  (${detail})` : ""}`);
    const own = path.join(dir, name);
    fs.mkdirSync(own);
    const n = new Net(pk3Path, port + PORTS_PER_CONFIG * worker, own);
    try { await CASES[name](n, check); } catch (e) { check("ran to its end", false, e.message); } finally { await n.close(); }
    return lines;
  }, { cost: ({ name }) => ({ hang: 2, rejoin: 1, flood: 1 })[name] ?? 0 });
  const lines = results.flat();
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}
compareNetJoinAdmission.netgame = true;

runScenarioIfMain(import.meta.url, () => ({ name: "netjoinadmission", port: 7880, configs: CONFIGS }), compareNetJoinAdmission);
