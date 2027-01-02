// [MGOOOOOO] What the server browser does with the answers servers give, made up here: more players than there are seats, a list cut off before its count, another version until they update, and one that comes after a server was
// picked; and with the answers of the server the player is on. Exit 0 when the game goes on answering, no other server's row changes, a server on another version is shown and REFRESH sees it update, the server picked stays the one
// picked, REFRESH reaches the player's own server, and a hole punch whose packet was lost doesn't put the later ones on the wrong server.
//
// The "rows" configuration looks at two rows alone: a server whose seats bots hold is marked full, and one that takes the row of a server that left has nothing of it.
//
// An engine without the fix asks for 32 GB at the answer cut before its file count, so give an old one a memory limit.
//
// usage:  node scenarios/browserreplies.mjs [port]
import dgram from "node:dgram";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline, readEngineLog } from "../src/netplay.mjs";
import { stopInstance } from "../src/launch.mjs";
import { readMenu, click } from "../src/ui.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { boxStats, decodePNG } from "../src/pngcore.mjs";
import { Message, Reader, unpackDatagram } from "../src/zanpacket.mjs";
import * as cap from "../src/capture.mjs";
import { buildWadDownloadWad } from "./waddownload.mjs";

const ASK = 199, ANSWER = 5660023, IGNORING = 5660024;
// [MGOOOOOO] A registry's list, as networkshared.h numbers it: the packet's command, then an entry of its own, a block of ports at one address, and the end.
const LIST_PART = 6, LIST_SERVER = 1, LIST_BLOCK = 8, LIST_PART_END = 7, LIST_END = 2;
// [MGOOOOOO] A hole punch as the game asks a registry for one, the registry's answer, and the mark of an answer that is the cookie to send back.
const PUNCH = 5660034, PUNCH_ANSWER = 10, PUNCH_COOKIE = -1;
// [MGOOOOOO] The asks that may wait for a cookie at once, and how long one waits before its packet counts as lost.
export const PUNCH_WAITS = 8, PUNCH_WAIT_MS = 5000;
export const ROWS = 1024;
const HAS = { name: 0x1, mapname: 0x8, maxclients: 0x10, files: 0x40, gametype: 0x80, numplayers: 0x80000, players: 0x100000, flagwords: 0x8000000 };
export const SEATS = 64;
// [MGOOOOOO] The longest an engine may take over one answer, which is far over a slow frame and far under the seconds a runaway count takes.
export const ANSWER_WITHIN_MS = 1500;

const socket = () => dgram.createSocket("udp4");
const bound = (s, port) => new Promise((resolve, reject) => { s.once("error", reject); s.bind(port, "127.0.0.1", () => resolve(s)); });

// [MGOOOOOO] The version a server of this engine gives, its first word, which the browser compares with its own.
export async function askVersion(port, waitMs = 8000) {
  const s = await bound(socket(), 0);
  try {
    return await new Promise((resolve, reject) => {
      const again = setInterval(() => s.send(question, port, "127.0.0.1"), 700);
      const late = setTimeout(() => { clearInterval(again); reject(new Error(`the server on ${port} never answered a launcher's question`)); }, waitMs);
      const question = new Message().long(ASK).long(HAS.name).long(0).long(0).sent();
      s.on("message", (data) => {
        const r = new Reader(unpackDatagram(data));
        if (r.long() !== ANSWER) return;
        clearInterval(again); clearTimeout(late);
        r.long();
        resolve(r.string().split(" ")[0]);
      });
      s.send(question, port, "127.0.0.1");
    });
  } finally { s.close(); }
}

// [MGOOOOOO] An answer up to its flags, then what the caller writes behind them.
const answer = (version, flags) => new Message().long(ANSWER).long(0).string(version).long(flags);

export const healthy = (version, name, players = 3, bots = false) => {
  const m = answer(version, HAS.name | HAS.mapname | HAS.maxclients | HAS.gametype | HAS.numplayers | HAS.players).string(name).string("MAP01").byte(16).byte(0).byte(0).byte(0).byte(players);
  for (let i = 0; i < players; i++) m.string(`Player ${i}`).short(i).short(40).byte(0).byte(bots ? 1 : 0).byte(1);
  return m.sent();
};
export const cutBeforeFiles = (version, name) => answer(version, HAS.name | HAS.files).string(name).sent();
export const cutBeforeFlagWords = (version, name) => answer(version, HAS.name | HAS.flagwords).string(name).sent();
export const cutBeforePlayers = (version, name) => answer(version, HAS.name | HAS.numplayers | HAS.players).string(name).sent();

// [MGOOOOOO] A registry's list of `count` servers at loopback addresses where nothing listens, in as many datagrams as it takes.
export function longList(count, each = 150) {
  const out = [];
  for (let at = 0; at < count; at += each) {
    const m = new Message().long(LIST_PART).byte(out.length);
    for (let i = at; i < Math.min(count, at + each); i++) m.byte(LIST_SERVER).byte(4).byte(127).byte(9).byte(i >> 8).byte(i & 255).short(9);
    out.push(m.byte(at + each < count ? LIST_PART_END : LIST_END).sent());
  }
  return out;
}
export const cutList = () => new Message().long(LIST_PART).byte(0).byte(LIST_BLOCK).sent();

// [MGOOOOOO] A registry with an empty list that gives a punch's first leg a cookie, unless it is for a server in `lost`, whose packet goes missing; every leg it hears goes into `heard`.
export const punchRegistry = (lost, heard) => (data) => {
  const r = new Reader(unpackDatagram(data));
  if (r.long() !== PUNCH) return new Message().long(LIST_PART).byte(0).byte(LIST_END).sent();
  const leg = { cookie: r.string(), server: r.string() };
  heard.push(leg);
  return leg.cookie || lost.has(leg.server) ? null : new Message().long(PUNCH_ANSWER).long(PUNCH_COOKIE).string("cookie").sent();
};

// [MGOOOOOO] A server or a registry made up of one socket: every question it hears gets what `reply` gives, one datagram or a list of them, or nothing.
export async function madeUp(reply) {
  const s = await bound(socket(), 0);
  const server = { asked: 0, reply, address: `127.0.0.1:${s.address().port}`, close: () => s.close() };
  s.on("message", (data, from) => { server.asked++; for (const out of [server.reply(data) || []].flat()) s.send(out, from.port, from.address); });
  s.on("error", () => {});
  return server;
}

const rows = async (c, waitMs) => (await c.rpc("browser.list", {}, waitMs))?.servers || [];
const rowOf = async (c, server) => (await rows(c)).find((r) => r.address === server.address);

async function until(check, waitMs) {
  for (const end = Date.now() + waitMs; ;) {
    const got = await check();
    if (got || Date.now() > end) return got;
    await cap.sleep(100);
  }
}

// [MGOOOOOO] How long the engine takes to answer once `ask` made it ask a made-up server or registry, the longest of a second's worth of questions; an engine that ended says so instead.
async function answersAfter(c, ask) {
  try {
    await ask();
    let longest = 0;
    for (const end = Date.now() + 1500; Date.now() < end; await cap.sleep(30)) {
      const from = Date.now();
      await rows(c, 60000);
      longest = Math.max(longest, Date.now() - from);
    }
    return { ms: longest, inLevel: !!(await c.rpc("sim.tic"))?.inlevel };
  } catch (e) { return { ended: e.message }; }
}

export function judgeHostile(what, { ms, ended, inLevel, neighbour, players }) {
  if (ended) return `FAIL ${what}: the game ended (${ended})`;
  const faults = [];
  if (!inLevel) faults.push("the player was thrown out of the level");
  if (!(ms <= ANSWER_WITHIN_MS)) faults.push(`the game stood still for ${(ms / 1000).toFixed(1)} s`);
  if (neighbour !== undefined && neighbour !== "Neighbour") faults.push(`the server listed after it is now called ${JSON.stringify(neighbour)}`);
  if (players !== undefined && !(players >= 0 && players <= SEATS)) faults.push(`it is listed with ${players} players`);
  return faults.length ? `FAIL ${what}: ${faults.join("; ")}` : `PASS ${what}: the game went on${players === undefined ? "" : `, ${players} players listed`}`;
}

// [MGOOOOOO] A server on another version with no other beside it, which the browser is to show greyed rather than call hidden.
export function judgeAlone({ drawn, said }) {
  return drawn ? "PASS a server on another version, the only one there: the browser shows it" : `FAIL a server on another version, the only one there: the browser shows no server and says ${JSON.stringify(said ?? "nothing")}`;
}

// [MGOOOOOO] The line under an empty PRIVATE tab while `listed` servers stand under PUBLIC.
export function judgeOtherTab(listed, said) {
  return said === `${listed} listed under PUBLIC` ? `PASS an empty PRIVATE tab beside ${listed} public servers: it says where they are` : `FAIL an empty PRIVATE tab beside ${listed} public servers: it says ${JSON.stringify(said ?? "nothing")}`;
}

// [MGOOOOOO] The legs a registry heard about `next`, asked for after one lost packet, and about `last`, asked for after a full list of them: each has to come back with the cookie that opens it.
export function judgePunch({ next, afterOne, last, afterMany }) {
  const faults = [];
  const opened = (legs) => legs.filter((l) => l.cookie).map((l) => l.server);
  if (!opened(afterOne).includes(next)) faults.push(`after one lost packet the registry is asked to open ${opened(afterOne).join(", ") || "nobody"} when ${next} is wanted`);
  if (!opened(afterMany).includes(last)) faults.push(`after ${PUNCH_WAITS} more it is asked to open ${opened(afterMany).join(", ") || "nobody"} when ${last} is wanted${afterMany.length ? "" : ", and hears nothing at all"}`);
  return faults.length ? `FAIL hole punches after lost packets: ${faults.join("; ")}` : `PASS hole punches after lost packets: the registry is asked to open the server that is wanted, after one and after ${PUNCH_WAITS} more`;
}

// [MGOOOOOO] The server the player is on, which changed its name before each REFRESH to one of `told`.
export function judgeInside(told, { listed, names }) {
  if (!listed) return "FAIL the server the player is on: it was never listed";
  const same = names.every((n, i) => n === told[i]);
  return same ? `PASS the server the player is on: the list took its name after each of ${told.length} REFRESHes` : `FAIL the server the player is on: named ${told.join(", ")} before each REFRESH, listed as ${names.map((n) => n ?? "nothing").join(", ")}`;
}

// [MGOOOOOO] What REFRESH did about a server that was on another version when it was first asked, and has our version since.
export function judgeUpdate({ greyed, asked, listed }) {
  if (!greyed) return "FAIL a server on another version: it was listed as one that can be joined";
  if (!asked) return "FAIL a server that updated to our version: REFRESH never asked it again, so it stays greyed";
  return listed ? "PASS a server that updated to our version: REFRESH asked it and it can be joined" : `FAIL a server that updated to our version: asked ${asked} times and still greyed`;
}

// [MGOOOOOO] The server the player picked, against the one the browser's panel names and the one JOIN asked once a busier server had come in above it.
export function judgePicked(picked, { before, after, back, asked }) {
  const faults = [];
  if (before !== picked) faults.push(`the panel showed ${before ?? "nothing"} right after the click`);
  if (after !== picked) faults.push(`the panel shows ${after ?? "nothing"} once another server answered`);
  if (back !== picked) faults.push(`it shows ${back ?? "nothing"} after a look at the PRIVATE tab`);
  if (asked !== picked) faults.push(`JOIN asked ${asked ?? "nobody"}`);
  return faults.length ? `FAIL a player who picked ${picked}: ${faults.join("; ")}` : `PASS a player who picked ${picked}: the panel and JOIN kept to it as another server answered`;
}

// [MGOOOOOO] The row of a server that left, taken by one that only says it ignores us, which nothing is known of.
export function judgeHandedOn({ left, asked, name }) {
  if (!left || !asked) return `FAIL a row that changes hands: ${left ? "the new server was never asked" : "the server that left stayed listed"}`;
  return name === undefined ? "PASS a row that changes hands: the new server has nothing of the one before" : `FAIL a row that changes hands: the new server is listed as ${JSON.stringify(name)}, the one before it`;
}

// [MGOOOOOO] The seats of a server that bots hold, drawn red as one that turns the next player away, by how much redder than green the words are.
export function judgeFull(says, redder) {
  if (redder === null) return `FAIL a server full of bots: no ${JSON.stringify(says)} to look at`;
  return redder >= 20 ? `PASS a server full of bots: ${says} is red` : `FAIL a server full of bots: ${says} is drawn as free (${redder.toFixed(1)} redder than green, needs 20)`;
}

// [MGOOOOOO] How much redder than green a label is drawn, its letters some three tenths as tall as four of them are wide.
export function labelRed(img, texts, words) {
  const t = texts.find((x) => x.text.trim() === words);
  if (!t || !img) return null;
  const { r, g } = boxStats(img, [t.x / img.w, t.y / img.h, Math.min(1, (t.x + t.w) / img.w), Math.min(1, (t.y + t.w * 0.3) / img.h)]);
  return r - g;
}

// [MGOOOOOO] What the browser's last line says of a list with no rows.
export function footerSays(texts) {
  const says = (re) => texts.map((t) => t.text.trim()).find((t) => re.test(t));
  return says(/^\d+ hidden|did not respond$|being hosted right now$|listed under/) ?? says(/^No servers|Looking for servers$/);
}

// [MGOOOOOO] Where a label of these very words is clicked, as a tooltip ("Servers anyone can join") or the console's last lines can hold them too.
export function labelSpot(texts, words) {
  const t = texts.find((x) => x.text.trim() === words);
  if (!t) throw new Error(`no label says just ${JSON.stringify(words)}`);
  return { x: t.x + Math.round((t.w || 0) / 2), y: t.y };
}
const press = async (c, words) => { const { x, y } = labelSpot((await readMenu(c)).texts, words); await click(c, x, y); };

// [MGOOOOOO] The name at the head of the browser's panel, which stands right of the list.
export const panelName = (texts, names) => texts.filter((t) => names.includes(t.text.trim())).sort((a, b) => b.x - a.x).find((t, _, all) => all.some((o) => o !== t && o.text.trim() === t.text.trim() && o.x < t.x))?.text.trim();

const ROW_WITHIN_MS = 4600;
const NEW_NAMES = ["Renamed once", "Renamed twice", "Renamed again"];

// [MGOOOOOO] The set's server under a new name before each of three REFRESHes, asked by the client that plays on it, so its answers come among the game's packets.
async function refreshInside(set) {
  const c = set.clients[0].c, server = { address: `127.0.0.1:${set.gamePort}` }, names = [];
  await c.rpc("browser.add", { address: server.address });
  const listed = !!(await until(() => rowOf(c, server), 8000));
  for (const name of listed ? NEW_NAMES : []) {
    await cap.exec(set.server.c, `sv_hostname "${name}"`);
    // [MGOOOOOO] Past the server's sv_queryignoretime.
    await cap.sleep(1300);
    await c.rpc("browser.refresh", {});
    await until(async () => (await rowOf(c, server))?.name === name, ROW_WITHIN_MS);
    names.push((await rowOf(c, server))?.name);
  }
  return { listed, names };
}

// [MGOOOOOO] The two rows in one engine, the one that leaves first, as the next new server takes the lowest free row.
async function playRows(set, make, withEngine, say) {
  const version = await askVersion(set.gamePort), SEATED = 16;
  await withEngine(async (c) => {
    const gone = await make(() => healthy(version, "The one before"));
    await c.rpc("browser.add", { address: gone.address });
    await until(() => rowOf(c, gone), 6000);
    const bots = await make(() => healthy(version, "Bots at every seat", SEATED, true));
    await c.rpc("browser.add", { address: bots.address });
    await until(() => rowOf(c, bots), 6000);
    await cap.exec(c, "openmenu ZA_Browser", { quietMs: 1200 });
    const out = fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-browserrows-")), says = `0/${SEATED}`;
    const file = await captureVulkan(c, path.join(out, "rows.png")), { texts } = await readMenu(c);
    say(judgeFull(says, labelRed(file && decodePNG(file), texts, says)));
    fs.rmSync(out, { recursive: true, force: true });
    gone.reply = () => null;
    for (let i = 0; i < 8 && (await rowOf(c, gone)); i++) {
      await c.rpc("browser.refresh", {});
      await until(async () => !(await rowOf(c, gone)), ROW_WITHIN_MS);
    }
    const left = !(await rowOf(c, gone)), next = await make(() => new Message().long(IGNORING).sent());
    await c.rpc("browser.add", { address: next.address });
    await until(() => next.asked > 0, 5000);
    await cap.sleep(500);
    say(judgeHandedOn({ left, asked: next.asked, name: (await rowOf(c, next))?.name }));
  });
}

export async function judgeNetplay(set, label, { config }) {
  if (config.players) {
    const line = judgeInside(NEW_NAMES, await refreshInside(set)).replace(" ", ` ${label} `);
    return { lines: [line], failed: line.startsWith("FAIL") ? 1 : 0 };
  }
  const lines = [], servers = [];
  const make = async (reply) => { const s = await madeUp(reply); servers.push(s); return s; };
  const say = (line) => lines.push(line.replace(" ", ` ${label} `));
  // [MGOOOOOO] Each answer meets an engine of its own, so one that ends the game leaves the next case standing.
  const withEngine = async (play, cvars = {}) => {
    const viewer = await addOffline(set, { cvars, args: ["+map", "MAP01"] });
    await cap.waitInLevel(viewer.c);
    try { await play(viewer.c, viewer.inst); } finally { viewer.c.close(); viewer.c = null; await stopInstance(viewer.inst); viewer.inst = null; }
  };
  try {
    if (config.rows) {
      await playRows(set, make, withEngine, say);
      return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
    }
    const version = await askVersion(set.gamePort);
    const hostile = [
      ["an answer with 200 players", (name) => healthy(version, name, 200)],
      ["an answer cut off before its players", (name) => cutBeforePlayers(version, name)],
      ["an answer cut off before its flag words", (name) => cutBeforeFlagWords(version, name)],
      ["an answer cut off before its file count", (name) => cutBeforeFiles(version, name)],
    ];
    for (const [what, reply] of hostile) {
      await withEngine(async (c) => {
        // [MGOOOOOO] The bad one takes the first row and the good one the row behind it, which is where a list too long would go on; it answers only once both stand.
        const bad = await make(() => null), good = await make(() => healthy(version, "Neighbour"));
        await c.rpc("browser.add", { address: bad.address });
        await c.rpc("browser.add", { address: good.address });
        if (!(await until(() => rowOf(c, good), 6000))) { say(`FAIL ${what}: the browser never listed the healthy server beside it`); return; }
        bad.reply = () => reply("Hostile");
        const seen = await answersAfter(c, () => c.rpc("browser.add", { address: bad.address }));
        const ended = seen.ended, neighbour = ended ? undefined : (await rowOf(c, good))?.name ?? "nothing";
        say(judgeHostile(what, { ...seen, neighbour, players: ended ? undefined : (await rowOf(c, bad))?.players }));
      });
    }
    for (const [what, reply] of [[`a registry that lists ${ROWS + 200} servers`, () => longList(ROWS + 200)], ["a registry's list cut off inside a block", cutList]]) {
      const registry = await make(reply);
      await withEngine(async (c) => {
        const seen = await answersAfter(c, () => c.rpc("browser.refresh", {}));
        say(registry.asked ? judgeHostile(what, seen) : `FAIL ${what}: the browser never asked it`);
      }, { cl_fua_serverregistry_list: registry.address });
    }
    {
      // [MGOOOOOO] Addresses kept for documents, which the game only names to the registry made up here.
      const far = (n) => `203.0.113.${n}:10666`, lost = new Set([far(1)]), heard = [];
      const registry = await make(punchRegistry(lost, heard));
      await withEngine(async (c) => {
        await c.rpc("browser.refresh", {});
        await until(() => registry.asked > 0, 5000);
        const legsOf = async (server) => { const from = heard.length; await cap.exec(c, `fua_punchtest ${server}`); await cap.sleep(400); return heard.slice(from); };
        await legsOf(far(1));
        const afterOne = await legsOf(far(2));
        for (let n = 10; n < 10 + PUNCH_WAITS; n++) { lost.add(far(n)); await legsOf(far(n)); }
        await cap.sleep(PUNCH_WAIT_MS + 500);
        say(judgePunch({ next: far(2), afterOne, last: far(3), afterMany: await legsOf(far(3)) }));
      }, { cl_fua_serverregistry_list: registry.address });
    }
    await withEngine(async (c) => {
      const s = await make(() => healthy("v0.0.1", "Behind"));
      await c.rpc("browser.add", { address: s.address });
      await until(() => s.asked > 0, 5000);
      await cap.sleep(700);
      const greyed = !(await rowOf(c, s));
      await cap.exec(c, "openmenu ZA_Browser", { quietMs: 1200 });
      const { texts } = await readMenu(c);
      say(judgeAlone({ drawn: texts.some((t) => t.text.trim() === "Behind"), said: footerSays(texts) }));
      s.reply = () => healthy(version, "Updated");
      // [MGOOOOOO] Past the re-check browser.add started, which the first answer settled.
      const before = s.asked;
      await c.rpc("browser.refresh", {});
      const listed = await until(() => rowOf(c, s), 5000);
      say(judgeUpdate({ greyed, asked: s.asked - before, listed: !!listed }));
    });
    await withEngine(async (c, inst) => {
      // [MGOOOOOO] The busiest server stands first, so the one that answers last takes the first row and moves the others down.
      const NAMES = ["Five play here", "Three play here", "One plays here", "Nine play here"], COUNTS = [5, 3, 1, 9];
      const games = [];
      for (let i = 0; i < NAMES.length; i++) games.push(await make(() => healthy(version, NAMES[i], COUNTS[i])));
      for (const s of games.slice(0, 3)) await c.rpc("browser.add", { address: s.address });
      await until(async () => (await rows(c)).length >= 3, 6000);
      await cap.exec(c, "openmenu ZA_Browser", { quietMs: 1200 });
      const picked = NAMES[1];
      await press(c, picked);
      const before = panelName((await readMenu(c)).texts, NAMES);
      await c.rpc("browser.add", { address: games[3].address });
      await until(() => rowOf(c, games[3]), 5000);
      const after = panelName((await readMenu(c)).texts, NAMES);
      await press(c, "PRIVATE");
      // [MGOOOOOO] As many as stand there, as a server that announces itself on the network joins the four.
      say(judgeOtherTab((await rows(c)).length, footerSays((await readMenu(c)).texts)));
      await press(c, "PUBLIC");
      const back = panelName((await readMenu(c)).texts, NAMES);
      // [MGOOOOOO] JOIN asks the server once more before it leaves the game, and from here on nobody answers.
      for (const s of games) s.reply = () => null;
      await press(c, "JOIN");
      // [MGOOOOOO] The log's last lines reach its file only once more follow, which a look at the menu writes.
      const asked = await until(async () => { await readMenu(c); return /Asking (.+) what it is running/.exec(readEngineLog(inst))?.[1]; }, 5000);
      say(judgePicked(picked, { before, after, back, asked }));
    });
  } finally { for (const s of servers) s.close(); }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [{ name: "browser", players: 0 }, { name: "rows", players: 0, rows: true }, { name: "inside", players: 1, serverCvars: { sv_queryignoretime: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "browserreplies", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
