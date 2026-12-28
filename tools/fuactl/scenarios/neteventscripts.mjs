// [Doruk-Aksoy] eventscripts.mjs's libraries hosted at snapshot level 3 with two clients (features/event-scripts): exit 0 when the server starts every event script in order with its event's three actors, each client starts the clientside one
// [Doruk-Aksoy] with the damaged actor as its activator, health and armor agree on every machine after halved and cancelled hits, and MAPINFO's fua_eventscript holds on the server over a map change.
//
// usage:  node scenarios/neteventscripts.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { actorRows, arriveOn, onSnapshots, result, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { buildEventsPk3, event, EVENT, linesOf, LISTED, MODE, ORDER, pointers, sameLines, TID } from "./eventscripts.mjs";

// [Doruk-Aksoy] The server starts all but the clientside script, which it sends.
export const SERVER_ORDER = ORDER.filter((n) => n !== "cs");

// [Doruk-Aksoy] The clientside script's starts in some text: the event, its first argument, and the class of its activator.
export const clientStarts = (text) => [...String(text).matchAll(/^zxcs (\d+) (-?\d+) -?\d+ class (\S*)\s*$/gm)].map((m) => `${m[1]} ${m[2]} ${m[3]}`);

const all = (set) => [set.server, ...set.clients];
// [Doruk-Aksoy] A command on one machine, and what the fixture logs on each in the tics after it.
async function run(set, command, { by = set.server, tics = 12 } = {}) {
  const heard = new Map(all(set).map((m) => [m, cap.listen(m.c)]));
  try {
    await cap.exec(by.c, command, { quietMs: 80 });
    await cap.waitTics(set.server.c, tics);
    await cap.sleep(150);
    return { server: linesOf(heard.get(set.server).text()), clients: set.clients.map((m) => [m, clientStarts(heard.get(m).text())]) };
  } finally { for (const h of heard.values()) h.off(); }
}
const mode = (set, m, delay = 0) => run(set, `puke 1 ${m} ${delay}`, { tics: 2 });
const hit = (set, target, by, damage) => run(set, `puke 2 ${target} ${by} ${damage}`);

const POST = "ZXEventPost", PLAYER = "ZXEventPlayer";
const both = (first, tid, names, armored = first) => [...event(EVENT.PREMOD, first, tid, names(EVENT.PREMOD)), ...event(EVENT.DAMAGED, armored, tid, names(EVENT.DAMAGED))];
// [Doruk-Aksoy] A hit's two starts on a client, where the scripts that arrive in a tic run in it last one first.
export const hitStarts = (cls, first, armored = first) => [`${EVENT.DAMAGED} ${armored} ${cls}`, `${EVENT.PREMOD} ${first} ${cls}`];
const clientFaults = (what, got, want) => got.clients.flatMap(([m, lines]) => sameLines(`${what}, ${who(m)}'s clientside script`, lines, want));

// [Doruk-Aksoy] A post's hit, a missile's three actors now and later, and a chat line, with the scripts `names` gives each event.
export async function judgeEvents(set, names) {
  const faults = [];
  await mode(set, MODE.LOG);
  const plain = await hit(set, TID.POST, TID.OTHER, 40);
  faults.push(...sameLines("a hit", plain.server, [...both(40, TID.POST, names), "dealt 40"]), ...clientFaults("a hit", plain, hitStarts(POST, 40)));
  const chat = await run(set, "say hello", { by: set.clients[0], tics: 20 });
  faults.push(...sameLines("a chat line", chat.server.map((l) => l.split(" ").slice(0, 3).join(" ")), names(EVENT.CHAT).map((n) => `ev ${n} ${EVENT.CHAT}`)));
  await mode(set, MODE.POINTERS, 20);
  const shot = await run(set, "puke 3", { tics: 50 });
  const read = (tag, inflictor) => pointers(tag, "onenamed", [TID.SHOT, TID.SHOOTER, inflictor]);
  const got = shot.server.filter((l) => l.startsWith("ptr"));
  const times = names(EVENT.PREMOD).includes("onenamed") ? 2 : 1;
  faults.push(...sameLines("a missile's actors", got, [...Array(times).fill(read("now", TID.MISSILE)), ...Array(times).fill(read("later", -1))]));
  return faults;
}

// [Doruk-Aksoy] A machine whose second post and first player are not at the health their halved hit left.
export function healthFaults(name, actors) {
  return [[POST, 990], [PLAYER, 90]].filter(([cls, health]) => !actors.some((a) => a.c === cls && a.health === health)).map(([cls, health]) => `${name} holds no ${cls} with ${health} health`);
}

// [Doruk-Aksoy] Hits halved and cancelled behind armor, on a post and on the first client's player, whose health and armor every machine then agrees on.
export async function judgeResults(set) {
  const faults = [];
  const one = set.clients[0];
  await run(set, `puke 8 ${TID.PLAYER}`, { by: one });
  for (const [tid, cls, full] of [[TID.SECOND, POST, 1000], [TID.PLAYER, PLAYER, 100]]) {
    await run(set, `puke 4 ${tid}`);
    await mode(set, MODE.HALF);
    faults.push(...clientFaults(`${tid}'s halved hit`, await hit(set, tid, TID.OTHER, 30), hitStarts(cls, 30, 20)));
    await mode(set, MODE.ZERO);
    faults.push(...sameLines(`${tid}'s cancelled hit`, (await hit(set, tid, TID.OTHER, 30)).server.slice(-1), ["dealt -1"]));
    faults.push(...sameLines(`${tid} after both`, (await run(set, `puke 5 ${tid}`)).server, [`state ${full - 10} 80`]));
  }
  await mode(set, MODE.LOG);
  for (const m of all(set)) faults.push(...healthFaults(who(m), await actorRows(m.c)));
  return faults;
}

const HEARS = { [EVENT.PREMOD]: ["twonamed", "two50"], [EVENT.DAMAGED]: ["onenamed", "twonamed", "two50"], [EVENT.CHAT]: ["twonamed", "two50"] };
const everyScript = () => SERVER_ORDER;
const listedScripts = (type) => HEARS[type];

// [Doruk-Aksoy] Each config's rounds on MAP01, then on MAP02, where the libraries load again.
async function judge(set, { names, results }) {
  const faults = await judgeEvents(set, names);
  if (results) faults.push(...await judgeResults(set));
  await cap.exec(set.server.c, "changemap MAP02", { quietMs: 300 });
  for (const m of all(set)) if (!await arriveOn(m, "MAP02")) faults.push(`${who(m)} never arrived on MAP02`);
  await cap.waitTics(set.server.c, 35);
  return [...faults, ...(await judgeEvents(set, names)).map((f) => `on MAP02, ${f}`)];
}

const ROUNDS = {
  plain: { names: everyScript, results: true, passed: "every script started in order with its event's actors, each client's clientside one with the damaged actor, and halved and cancelled hits left all machines agreeing" },
  listed: { names: listedScripts, results: false, passed: "listed scripts started for their own events alone on both maps, and the clientside script on every client" },
};

export async function judgeNetplay(set, label, { config }) {
  await cap.waitTics(set.server.c, 35);
  return result(label, await judge(set, ROUNDS[config.name]), ROUNDS[config.name].passed);
}

const LEVEL3 = { fua_snap_nolegacy: 3, sv_nomonsters: 0 };
export const CONFIGS = onSnapshots([
  { name: "plain", players: 2, serverCvars: LEVEL3 },
  { name: "listed", players: 2, serverCvars: LEVEL3, wad: buildEventsPk3(LISTED) },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "neteventscripts", wad: buildEventsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
