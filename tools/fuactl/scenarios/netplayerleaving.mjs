// [Doruk-Aksoy] The event before a leaving player loses their body (features/player-leaving) in a netgame at snapshot level 3: exit 0 when each way to leave fires GAMEEVENT_FUA_PLAYERLEAVING once with the player's whole inventory, account and
// [Doruk-Aksoy] custom values, before the DISCONNECT scripts, whose runs and GAMEEVENT_PLAYERLEAVESSERVER's stay as they were; a true spectator, a new dead spectator and a map change fire none; the last player's save is in the database of a server killed at once;
// [Doruk-Aksoy] and a handler that kicks, kills, removes, revives, morphs or outwaits its player, or restarts the map, breaks nothing.
//
// usage:  node scenarios/netplayerleaving.mjs [port] [--config leave,spectate,dead,answers,idle,last,unhandled]
import fs from "node:fs";
import path from "node:path";
import { DatabaseSync } from "node:sqlite";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { joinGame, readEngineLog, serverArgs } from "../src/netplay.mjs";
import { addPlayerStarts, arriveOn, onSnapshots, result } from "../src/netacs.mjs";
import { enginePid, launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { setSuspended } from "../src/suspend.mjs";
import { scaled } from "../src/timeouts.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

export const WHY = { DISCONNECT: 0, SPECTATE: 1 };
// [Doruk-Aksoy] What leaving.bcs's event script does to its player, and the scripts that ready one.
export const ANSWER = { NONE: 0, KICK: 1, KILL: 2, REMOVE: 3, MAP: 4, REVIVE: 5, MORPH: 6, WAIT: 7 };
export const SCRIPT = { ANSWER: 10, EQUIP: 11, MORPH: 12, KILL: 13, SKULL: 14, SPECTATOR: 15, CLOCK: 16, SAVED: 17, PROGRESS: 18 };
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] A pawn a script can remove or turn into its skull, and a morph that lasts.
export const DECORATE = `ACTOR ZxPlayer : DoomPlayer
{
  States
  {
  ZxGone:
    TNT1 A 0
    Stop
  ZxSkull:
    PLAY W 1 A_SkullPop
    PLAY W -1
    Stop
  }
}
ACTOR ZxMorphed : PlayerPawn
{
  Player.DisplayName "ZxMorphed"
  States
  {
  Spawn:
    PLAY A -1
    Stop
  See:
    PLAY ABCD 4
    Loop
  }
}
ACTOR ZxMorphPower : PowerMorph
{
  PowerMorph.PlayerClass "ZxMorphed"
  Powerup.Duration 100000
}
ACTOR ZxMorphGiver : PowerupGiver
{
  +INVENTORY.AUTOACTIVATE
  Inventory.MaxAmount 0
  Powerup.Type "ZxMorphPower"
}
`;
// [Doruk-Aksoy] `handled` false keeps the event script to an event nobody fires here, so the engine finds no handler for the leaving one.
export const mapinfo = (handled = true) => `gameinfo
{
\tplayerclasses = "ZxPlayer"
\taddcustomdata = "zxvalue", "int", 0
${handled ? "" : `\tfua_eventscript = "ZxLeaving", "GAMEEVENT_CHAT"\n\tfua_eventscript = "ZxLeft", "GAMEEVENT_PLAYERLEAVESSERVER"\n`}}
`;

export function buildLeavingPk3({ handled = true } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 64], [640, 64], [896, 64]]);
  return pk3([
    ...["MAP01", "MAP02"].map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m)) })),
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: mapinfo(handled) },
    { name: "acs/leaving.o", data: fs.readFileSync(fileURLToPath(new URL("../fixtures/playerleaving/leaving.o", import.meta.url))) }, { name: "LOADACS.txt", data: "leaving\n" },
  ]);
}

const LEAVE = /zxleave player (-?\d+) why (-?\d+) activator (-?\d+) ingame (\d) spectator (\d) loggedin (\d) health (-?\d+) shells (\d+) shotgun (\d+) custom (-?\d+) saved (-?\d+) class (\S*) account <([^>]*)>/;
const FIELDS = ["player", "why", "activator", "ingame", "spectator", "loggedin", "health", "shells", "shotgun", "custom", "saved"];
// [Doruk-Aksoy] The leave lines of a log in order: { kind: "leave", ... } from the event, "disconnect" and "left" from the scripts that always ran.
export function leavesIn(text) {
  const out = [];
  for (const line of String(text).split("\n")) {
    const leave = LEAVE.exec(line), later = /zx(disconnect|left) player (-?\d+)/.exec(line);
    if (leave) out.push({ kind: "leave", ...Object.fromEntries(FIELDS.map((f, i) => [f, Number(leave[i + 1])])), class: leave[12], account: leave[13] });
    else if (later) out.push({ kind: later[1], player: Number(later[2]) });
  }
  return out;
}

// [Doruk-Aksoy] What a player on the server with everything script 11 gave has in the event.
export const WHOLE = { ingame: 1, spectator: 0, loggedin: 1, health: 100, shells: 17, shotgun: 1, custom: 5, saved: 17, class: "ZxPlayer" };
// [Doruk-Aksoy] What is wrong with one leave: `order` names the lines it must log, in order, and `want` the event's facts, a function judging one itself.
export function leaveFaults(what, text, player, order, want = {}) {
  const got = leavesIn(text);
  const kinds = got.map((l) => l.kind).join(" ");
  if (kinds !== order) return [`${what}: logged <${kinds}>, not <${order}>`];
  const faults = got.filter((l) => l.player !== player).map((l) => `${what}: ${l.kind} names player ${l.player}, not ${player}`);
  const leave = got.find((l) => l.kind === "leave");
  if (!leave) return faults;
  if (!leave.account && want.loggedin !== 0) faults.push(`${what}: no account name`);
  for (const [key, value] of Object.entries({ ...WHOLE, activator: player, ...want })) {
    if (typeof value === "function" ? !value(leave[key]) : leave[key] !== value) faults.push(`${what}: ${key} ${leave[key]}${typeof value === "function" ? "" : `, not ${value}`}`);
  }
  return faults;
}
export const DEAD = (health) => health <= 0;
// [Doruk-Aksoy] Both later scripts start as the player goes and run on the next tic, the one started last first.
const GONE = "leave left disconnect";
const TO_SPECTATE = "leave disconnect";

const puke = (set, script, arg) => cap.exec(set.server.c, `puke ${script} ${arg}`, { quietMs: 120 });
const answer = (set, a) => puke(set, SCRIPT.ANSWER, a);
const logOf = (set) => readEngineLog(set.server.inst);
const allOf = (order) => (order ? order.split(" ") : []);

// [Doruk-Aksoy] What the server logs from `act` until it logged as many leave lines as `order` names, then for half a second more, in which nothing may follow.
async function logged(set, act, order, timeoutMs = scaled(8000)) {
  const from = logOf(set).length, since = () => logOf(set).slice(from);
  await act();
  for (const end = Date.now() + timeoutMs; leavesIn(since()).length < Math.max(1, allOf(order).length) && Date.now() < end;) {
    if (!order && Date.now() > end - timeoutMs + 1500) break;
    await cap.sleep(50);
  }
  await cap.sleep(500);
  return since();
}
async function join(set, m) {
  if ((await m.c.rpc("net.state", {}))?.connection !== "active") await cap.exec(m.c, `connect 127.0.0.1:${set.gamePort}`, { quietMs: 200 });
  const { joined } = await joinGame(m, set.server.c, { timeoutMs: scaled(30000) });
  if (!joined) throw new Error(`a client never got back into the game: ${JSON.stringify(await m.c.rpc("net.state", {}))}, the server's log ends <${logOf(set).slice(-900)}>`);
}
async function equip(set, m) {
  await cap.waitTics(set.server.c, 5);
  await puke(set, SCRIPT.EQUIP, m.player);
}
// [Doruk-Aksoy] One leave of a client that is back in the game with everything, readied by `ready`.
async function oneLeave(set, m, { what, order = GONE, want = {}, act, ready = async () => {} }) {
  await join(set, m);
  await equip(set, m);
  await ready();
  const { player } = m;
  return leaveFaults(what, await logged(set, () => act(player), order), player, order, want);
}
const says = (m, command) => () => cap.exec(m.c, command, { quietMs: 80 });
const orders = (set, command) => () => cap.exec(set.server.c, command, { quietMs: 80 });

// [Doruk-Aksoy] A client that hangs up while it connects, tried until it is gone before the server says it has connected, fires nothing.
async function leaveConnecting(set, m, tries = 10) {
  for (let i = 0; i < tries; i++) {
    const from = logOf(set).length, since = () => logOf(set).slice(from);
    await cap.exec(m.c, `connect 127.0.0.1:${set.gamePort}`, { quietMs: 0 });
    for (const end = Date.now() + scaled(10000); !/Connect \(v/.test(since()) && Date.now() < end;) await cap.sleep(5);
    await cap.exec(m.c, "disconnect", { quietMs: 0 });
    await cap.sleep(700);
    const kinds = leavesIn(since()).map((l) => l.kind).filter((k) => k !== "left");
    if (kinds.length) return [`leaving while connecting logged <${kinds.join(" ")}>`];
    if (/Connect \(v/.test(since()) && !/has connected/.test(since())) return [];
  }
  return [`no client left while connecting in ${tries} tries`];
}

// [Doruk-Aksoy] Every way off the server, then what fires none, and the `map` command, which takes everybody off it.
export async function judgeLeave(set) {
  const [stays, m] = set.clients;
  const by = { why: WHY.DISCONNECT };
  const faults = [
    ...await oneLeave(set, m, { what: "disconnect", want: by, act: says(m, "disconnect") }),
    ...await oneLeave(set, m, { what: "a kick", want: by, act: (p) => orders(set, `kick_idx ${p}`)() }),
    ...await oneLeave(set, m, { what: "reconnect", want: by, act: says(m, "reconnect") }),
    ...await oneLeave(set, m, { what: "leaving morphed", want: by, act: says(m, "disconnect"), ready: () => puke(set, SCRIPT.MORPH, m.player) }),
    ...await oneLeave(set, m, { what: "leaving dead", want: { ...by, health: DEAD }, act: says(m, "disconnect"), ready: () => puke(set, SCRIPT.KILL, m.player) }),
    ...await oneLeave(set, m, { what: "leaving as a skull", want: { ...by, health: DEAD, class: "BloodySkull" }, act: says(m, "disconnect"),
      ready: async () => { await puke(set, SCRIPT.KILL, m.player); await puke(set, SCRIPT.SKULL, m.player); await cap.waitTics(set.server.c, 5); } }),
  ];
  faults.push(...await leaveConnecting(set, m));
  await join(set, m);
  faults.push(...leaveFaults("changemap", await logged(set, async () => { await orders(set, "changemap MAP02")(); await Promise.all(set.clients.map((c) => arriveOn(c, "MAP02"))); }, ""), m.player, ""));
  const text = await logged(set, orders(set, "map MAP01"), "leave leave");
  const who = leavesIn(text).filter((l) => l.kind === "leave").map((l) => l.player).sort().join();
  if (who !== [stays.player, m.player].sort().join()) faults.push(`the map command: events for players <${who}>, not one for each`);
  return faults;
}

// [Doruk-Aksoy] Every way to the spectators, and a true spectator leaving.
export async function judgeSpectate(set) {
  const [, m] = set.clients;
  const by = { why: WHY.SPECTATE }, order = TO_SPECTATE;
  const faults = await oneLeave(set, m, { what: "spectate", order, want: by, act: says(m, "spectate") });
  faults.push(...leaveFaults("a true spectator leaving", await logged(set, says(m, "disconnect"), "left"), m.player, "left"));
  faults.push(...await oneLeave(set, m, { what: "forcespec", order, want: by, act: (p) => orders(set, `forcespec_idx ${p}`)() }));
  faults.push(...await oneLeave(set, m, { what: "spectating morphed", order, want: by, act: says(m, "spectate"), ready: () => puke(set, SCRIPT.MORPH, m.player) }));
  faults.push(...await oneLeave(set, m, { what: "spectating dead", order, want: { ...by, health: DEAD }, act: says(m, "spectate"), ready: () => puke(set, SCRIPT.KILL, m.player) }));
  faults.push(...await oneLeave(set, m, { what: "spectating as a skull", order, want: { ...by, health: DEAD, class: "BloodySkull" }, act: says(m, "spectate"),
    ready: async () => { await puke(set, SCRIPT.KILL, m.player); await puke(set, SCRIPT.SKULL, m.player); await cap.waitTics(set.server.c, 5); } }));
  return faults;
}

// [Doruk-Aksoy] Survival seconds before a round starts, long enough for every client to join, as one who comes later waits for the next.
const COUNTDOWN = 40;
// [Doruk-Aksoy] In survival with one life and kept inventories: two players die into dead spectators, one then spectates and one leaves, with the handler of the first trying to revive them.
export async function judgeDead(set) {
  const [, one, two] = set.clients;
  const faults = [];
  const spectator = async (m) => Number(/zxspectator (\d)/.exec(await cap.exec(set.server.c, `puke ${SCRIPT.SPECTATOR} ${m.player}`, { quietMs: 200 }))?.[1]);
  for (const end = Date.now() + scaled((COUNTDOWN + 20) * 1000); !/zxinprogress 1/.test(await puke(set, SCRIPT.PROGRESS, "")) && Date.now() < end;) await cap.sleep(500);
  await cap.waitTics(set.server.c, 10);
  for (const m of [one, two]) {
    await equip(set, m);
    faults.push(...leaveFaults("becoming a dead spectator", await logged(set, async () => {
      await puke(set, SCRIPT.KILL, m.player);
      for (let left = 60; left > 0 && await spectator(m) !== 2; left--) { await cap.exec(m.c, "+use", { quietMs: 60 }); await cap.exec(m.c, "-use", { quietMs: 60 }); }
    }, ""), m.player, ""));
    if (await spectator(m) !== 2) return [...faults, `player ${m.player} never became a dead spectator`];
  }
  await answer(set, ANSWER.REVIVE);
  const spectated = await logged(set, says(one, "spectate"), TO_SPECTATE);
  faults.push(...leaveFaults("a dead spectator spectating", spectated, one.player, TO_SPECTATE, { why: WHY.SPECTATE, ingame: 0, spectator: 2, health: () => true }));
  if (!/zxanswer 5 result 0/.test(spectated)) faults.push("the handler revived a dead spectator on the way out");
  if (await spectator(one) !== 1) faults.push(`after spectating PlayerIsSpectator is ${await spectator(one)}, not 1`);
  await answer(set, ANSWER.NONE);
  faults.push(...leaveFaults("a dead spectator leaving", await logged(set, says(two, "disconnect"), GONE), two.player, GONE, { why: WHY.DISCONNECT, ingame: 0, spectator: 2, health: () => true }));
  return faults;
}

// [Doruk-Aksoy] Handlers that act on their player, on each way out: one event and one DISCONNECT run each, the server up, and nothing said after a Delay.
export async function judgeAnswers(set) {
  const [stays, m] = set.clients;
  const faults = [];
  for (const [name, a] of Object.entries(ANSWER).filter(([name]) => !["NONE", "REVIVE", "MAP"].includes(name))) {
    await answer(set, a);
    const from = logOf(set).length;
    faults.push(...await oneLeave(set, m, { what: `leaving, answered ${name}`, want: { why: WHY.DISCONNECT }, act: says(m, "disconnect") }));
    // [Doruk-Aksoy] The server drops a client without a body, a spectator too, and does not tell it, so the client leaves by itself before it comes back.
    const order = a === ANSWER.REMOVE ? `${TO_SPECTATE} left` : TO_SPECTATE;
    faults.push(...await oneLeave(set, m, { what: `spectating, answered ${name}`, order, want: { why: WHY.SPECTATE }, act: says(m, "spectate") }));
    if (a === ANSWER.REMOVE) await cap.exec(m.c, "disconnect", { quietMs: 200 });
    const text = logOf(set).slice(from);
    if (a === ANSWER.KICK && /zxanswer 1 result 1/.test(text)) faults.push("KickFromGame said it moved a player who was leaving");
    if (/zxlate/.test(text)) faults.push(`a handler of ${name} went on after its Delay`);
    if (a !== ANSWER.WAIT && !new RegExp(`zxanswer ${a} result`).test(text)) faults.push(`the handler never did ${name}`);
  }
  // [Doruk-Aksoy] The map command drops everybody at once, the player whose event runs it included.
  await answer(set, ANSWER.MAP);
  await join(set, m);
  const text = await logged(set, says(m, "disconnect"), "leave leave");
  const events = leavesIn(text).filter((l) => l.kind === "leave").map((l) => l.player).sort().join();
  if (events !== [stays.player, m.player].sort().join()) faults.push(`a handler that ran the map command: events for players <${events}>, not one for each`);
  await cap.waitInLevel(set.server.c, scaled(30000));
  return faults;
}

// [Doruk-Aksoy] A client that hangs until the server drops it, and one that stands idle for sv_afk2spec's minute.
export async function judgeIdle(set) {
  const [hangs, idles] = set.clients;
  for (const m of [hangs, idles]) await equip(set, m);
  const pid = enginePid(hangs.inst);
  setSuspended(pid, true);
  let text;
  try { text = await logged(set, async () => {}, `${GONE} ${TO_SPECTATE}`, scaled(90000)); } finally { setSuspended(pid, false); }
  const of = (m) => text.split("\n").filter((l) => new RegExp(`zx\\w+ player ${m.player} ?`).test(l)).join("\n");
  const kept = /AFK for 1 minute/.test(text) ? [] : ["the server never put the idle player to the spectators"];
  return [...kept, ...leaveFaults("a timeout", of(hangs), hangs.player, GONE, { why: WHY.DISCONNECT }), ...leaveFaults("being idle", of(idles), idles.player, TO_SPECTATE, { why: WHY.SPECTATE })];
}

// [Doruk-Aksoy] The number the event saved for an account as another process reads it from the file, or null.
export function savedIn(file, account) {
  const db = new DatabaseSync(file, { readOnly: true });
  try { return Number(db.prepare("SELECT Value FROM Zandronum WHERE Namespace='zxleave' AND KeyName=?").get(account)?.Value ?? NaN) || null; } finally { db.close(); }
}

// [Doruk-Aksoy] The only player leaves with sv_fua_emptytics 0, so no later tic of the game runs, and the server is killed a second later, then started again for them to come back to.
export async function judgeLast(set, { config, wadPath, iwad, map }) {
  const [m] = set.clients;
  await equip(set, m);
  const text = await logged(set, says(m, "disconnect"), "leave");
  const [leave] = leavesIn(text);
  if (leave?.kind !== "leave" || leave.shells !== WHOLE.shells) return [`the last player's leave logged ${JSON.stringify(leave)}`];
  await cap.sleep(500);
  set.server.c.close();
  await stopInstance(set.server.inst, 4000, { signal: "SIGKILL" });
  const saved = savedIn(config.serverCvars.databasefile, leave.account);
  const faults = saved === WHOLE.shells ? [] : [`the killed server's file holds ${saved} for the last player, not ${WHOLE.shells}`];
  // [Doruk-Aksoy] In the first one's user folder, since a player's account goes with the server's key.
  const inst = await launchInstance({ port: set.basePort, iwad, map, userDir: path.join(set.server.inst.logDir, "profile"), extraArgs: serverArgs({ files: [wadPath], gamePort: set.gamePort }), cvars: config.serverCvars });
  set.server = { inst, c: null, role: "server" };
  set.server.c = await attach(inst);
  await cap.waitInLevel(set.server.c, scaled(60000));
  await join(set, m);
  const back = Number(/zxsaved (\d+)/.exec(await puke(set, SCRIPT.SAVED, m.player))?.[1]);
  if (back !== WHOLE.shells) faults.push(`back on the server started again the player has ${back} saved, not ${WHOLE.shells}`);
  return faults;
}

// [Doruk-Aksoy] With no handler listed for the event the leave scripts log what they always did.
export async function judgeUnhandled(set) {
  const [, m] = set.clients;
  const faults = await oneLeave(set, m, { what: "unhandled disconnect", order: "left disconnect", act: says(m, "disconnect") });
  faults.push(...await oneLeave(set, m, { what: "unhandled spectate", order: "disconnect", act: says(m, "spectate") }));
  return faults;
}

const JUDGES = {
  leave: [judgeLeave, "disconnect, a kick, reconnect, and leaving morphed, dead or as a skull each fired one event with the whole inventory, account and custom value before DISCONNECT; hanging up while connecting and changemap fired none and map one a player"],
  spectate: [judgeSpectate, "spectate and forcespec, morphed, dead and as a skull too, each fired one event with the whole inventory; a true spectator leaving fired none"],
  dead: [judgeDead, "becoming a dead spectator fired none, and then spectating or leaving fired one with the inventory they kept, whose handler could not revive them"],
  answers: [judgeAnswers, "handlers that kicked, killed, removed, morphed and outwaited their player left one event and one DISCONNECT run each, and one that ran the map command one event a player"],
  idle: [judgeIdle, "a client that timed out and one put to the spectators for standing idle fired one event each"],
  last: [judgeLast, "the last player's save was in the file of a server killed a second later, and theirs again once it was started anew"],
  unhandled: [judgeUnhandled, "with no handler DISCONNECT and GAMEEVENT_PLAYERLEAVESSERVER ran as before"],
};

export async function judgeNetplay(set, label, { config, ...files }) {
  const [judge, passed] = JUDGES[config.name];
  await cap.waitTics(set.server.c, 20);
  return result(label, await judge(set, { ...files, config }), passed);
}

const CALM = { sv_limitcommands: 0 };
export const configs = (dir) => onSnapshots([
  { name: "leave", players: 2 },
  { name: "spectate", players: 2 },
  { name: "dead", players: 3, serverCvars: { survival: 1, sv_maxlives: 1, sv_survivalcountdowntime: COUNTDOWN, sv_deadplayerscankeepinventory: 1 } },
  { name: "answers", players: 2 },
  { name: "idle", players: 2, serverCvars: { sv_afk2spec: 1 } },
  { name: "last", players: 1, serverCvars: { sv_fua_emptytics: 0, databasefile: path.join(dir, "last.db").replace(/\\/g, "/") } },
  { name: "unhandled", players: 2, wad: buildLeavingPk3({ handled: false }) },
].map((c) => ({ ...c, serverCvars: { ...CALM, ...(c.serverCvars || {}) } })));

runScenarioIfMain(import.meta.url, () => ({ name: "netplayerleaving", wad: buildLeavingPk3(), maps: ["MAP01"], configs: configs(tempDir("fua-leaving-")), judgeNetplay }), compareNetplay);
