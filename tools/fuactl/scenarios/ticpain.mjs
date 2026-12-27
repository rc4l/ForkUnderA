// [Doruk-Aksoy] PainThreshold judged once a tic (features/tic-pain), alone and hosted: exit 0 when posts that count their pains flinch once for hits that reach it together, never for a tic that falls short of it or for hits a tic apart, keep a pain a hit without one, and read, set and check it as APROP_FUA_PainThreshold; hosted, each client draws every post in the state the server holds.
//
// usage:  node scenarios/ticpain.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, judgeChecksCounter, counterValue, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline } from "../src/template.mjs";
import { drawnRows } from "./netburrow.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const COUNTER_CVAR = "zx_ticpain_wrong";
export const APROP_FUA_PainThreshold = 65;
export const THRESHOLD = 40;
const POST = "ZXPainPost", PLAIN = "ZXPainPlain", SHOOTER = "ZXPainShooter";
const HANDS = { hand: { cls: "ZXPainHand", ed: 15203, tid: 91 }, soft: { cls: "ZXPainSoft", ed: 15204, tid: 92, flag: "+PAINLESS" }, force: { cls: "ZXPainForce", ed: 15205, tid: 93, flag: "+FORCEPAIN" } };
const ED = { [POST]: 15200, [PLAIN]: 15201, [SHOOTER]: 15202 };
const SHOOTER_TID = 90;
export const PELLETS = { count: 7, damage: 10 };

const hit = (damage, by = "hand", type = "Normal") => ({ damage, by, type });
const times = (n, h) => Array.from({ length: n }, () => h);

// [Doruk-Aksoy] Each post: the threshold a script sets it, what hits it in one tic and in the next, and the pains and fire pains it must count.
export const CASES = [
  { what: "seven hits of 10 in a tic", first: times(7, hit(10)), pains: 1 },
  { what: "four hits of 10 that just reach 40", first: times(4, hit(10)), pains: 1 },
  { what: "one hit of 40", first: [hit(40)], pains: 1 },
  { what: "one hit of 39", first: [hit(39)], pains: 0 },
  { what: "30 in each of two tics", first: [hit(30)], second: [hit(30)], pains: 0 },
  { what: "50 in each of two tics", first: [hit(50)], second: [hit(50)], pains: 2 },
  { what: "three hits of 10 without a threshold", cls: PLAIN, first: times(3, hit(10)), pains: 3 },
  { what: "100 of +PAINLESS damage alone", first: [hit(100, "soft")], pains: 0 },
  { what: "5 after 100 of +PAINLESS damage", first: [hit(100, "soft"), hit(5)], pains: 1 },
  { what: "5 before 100 of +PAINLESS damage", first: [hit(5), hit(100, "soft")], pains: 1 },
  { what: "+FORCEPAIN below the threshold, then 70", first: [hit(1, "force"), ...times(7, hit(10))], pains: 1 },
  { what: "a tic whose hardest hit is fire", first: [hit(10), hit(35, "hand", "Fire"), hit(10)], pains: 0, fire: 1 },
  { what: "seven hits of 10 under a threshold ACS set to 100", set: 100, first: times(7, hit(10)), pains: 0 },
  { what: "seven hits of 10 under a threshold ACS set to 0", set: 0, first: times(7, hit(10)), pains: 7 },
  { what: "a death within the tic", first: times(7, hit(2000)), pains: 0, dies: true },
  { what: "a seven-pellet shot", shot: true, first: [], pains: 1 },
].map((c, i) => ({ cls: POST, second: [], fire: 0, ...c, tid: 10 + i }));

const STRINGS = [COUNTER_CVAR, "user_pains", "user_fire", "Normal", "Fire", "Shoot"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] Statues rather than monsters, so offline's sv_nomonsters keeps them, each holding a frame of its own once hurt.
const post = (name, ed, threshold) => `actor ${name} ${ed}
{
  +SOLID +SHOOTABLE +NOBLOOD +DONTTHRUST
  Radius 16
  Height 56
  Health 10000
  PainChance 256
${threshold ? `  PainThreshold ${threshold}\n` : ""}  var int user_pains;
  var int user_fire;
  states
  {
  Spawn:
    POSS A -1
    stop
  Pain:
    POSS G 0 A_SetUserVar("user_pains", user_pains + 1)
    POSS G -1
    stop
  Pain.Fire:
    POSS E 0 A_SetUserVar("user_fire", user_fire + 1)
    POSS E -1
    stop
  Death:
    POSS L -1
    stop
  }
}
`;
const statue = (name, ed, flags = "", states = "") => `actor ${name} ${ed}\n{\n  ${flags}\n  Radius 16\n  Height 56\n  states\n  {\n  Spawn:\n    POSS B -1\n    stop\n${states}  }\n}\n`;
export const DECORATE = post(POST, ED[POST], THRESHOLD) + post(PLAIN, ED[PLAIN], 0)
  + Object.values(HANDS).map((h) => statue(h.cls, h.ed, h.flag)).join("")
  + statue(SHOOTER, ED[SHOOTER], "", `  Shoot:\n    POSS F 1 A_CustomBulletAttack(0, 0, ${PELLETS.count}, ${PELLETS.damage}, "BulletPuff", 0, CBAF_AIMFACING | CBAF_NORANDOM)\n    goto Spawn\n`);

const prop = (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_FUA_PainThreshold, PCD.GETACTORPROPERTY];
const setProp = (tid, value) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_FUA_PainThreshold, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];
const READ = {
  prop,
  check: ([tid, value]) => callFunc(ACSF.CheckActorProperty, [tid, APROP_FUA_PainThreshold, value]),
  user: ([tid, name]) => callFunc(ACSF.GetUserVariable, [tid, S[name]]),
};
const tidOf = (match) => CASES.find(match).tid;
const SET = tidOf((c) => c.set === 100), CLASS = CASES[0].tid, BARE = tidOf((c) => c.cls === PLAIN);

// [Doruk-Aksoy] Two scripts of checks, since a counter cvar holds 30.
export const PAIN_CHECKS = CASES.map((c) => [`${c.what}: its pains`, "user", [c.tid, "user_pains"], c.pains]);
export const OTHER_CHECKS = [
  ...CASES.map((c) => [`${c.what}: its fire pains`, "user", [c.tid, "user_fire"], c.fire]),
  ["the class's threshold read by ACS", "prop", CLASS, THRESHOLD],
  ["no threshold read by ACS", "prop", BARE, 0],
  ["the threshold ACS set", "prop", SET, 100],
  ["CheckActorProperty of the threshold ACS set", "check", [SET, 100], 1],
  ["CheckActorProperty of another value", "check", [SET, THRESHOLD], 0],
];
export const CHECK_SCRIPTS = [[2, PAIN_CHECKS], [3, OTHER_CHECKS]];

const strike = (tid, h) => [...callFunc(ACSF.DamageActor, [tid, 0, HANDS[h.by].tid, 0, h.damage, S[h.type]]), PCD.DROP];

// [Doruk-Aksoy] Script 1: the thresholds a script sets, then every post's first tic of hits and, a tic later, its second.
export function hitScript() {
  return [...CASES.filter((c) => c.set !== undefined).flatMap((c) => setProp(c.tid, c.set)),
    ...CASES.flatMap((c) => c.first.flatMap((h) => strike(c.tid, h))),
    PCD.PUSHNUMBER, SHOOTER_TID, PCD.PUSHNUMBER, S.Shoot, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP,
    PCD.DELAYDIRECT, 1, ...CASES.flatMap((c) => c.second.flatMap((h) => strike(c.tid, h))), PCD.TERMINATE];
}

export function buildPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1280, 768, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 64, angle: 90, type: 1 });
  Object.values(HANDS).forEach((h, i) => m.thing({ x: 96 + 96 * i, y: 192, angle: 90, type: h.ed, id: h.tid }));
  // [Doruk-Aksoy] The shot post stands alone in a row with the shooter, so every pellet lands on it.
  CASES.forEach((c, i) => m.thing({ ...(c.shot ? { x: 640, y: 320 } : { x: 96 + 128 * (i % 8), y: 512 + 128 * Math.floor(i / 8) }), angle: 270, type: ED[c.cls], id: c.tid }));
  m.thing({ x: 384, y: 320, angle: 0, type: ED[SHOOTER], id: SHOOTER_TID });
  // [Doruk-Aksoy] The checks come first and take their starts, as checksScript's jumps need.
  const scripts = [...CHECK_SCRIPTS.map(([number, checks]) => ({ code: (at) => checksScript(checks, READ, { at }), open: false, number })), { code: hitScript(), open: false, number: 1 }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` }]);
}

const isPost = (a) => a.c === POST || a.c === PLAIN;
const looks = (a) => `${a.sprite} ${a.frame}`;

// [Doruk-Aksoy] The posts a client draws in another state than the server's, or not at all.
export function judgeDrawn(server, drawn) {
  const byId = new Map(drawn.filter(isPost).map((a) => [a.netid, a]));
  return server.filter(isPost).flatMap((a) => {
    const seen = byId.get(a.netid);
    if (!seen) return [`post ${a.netid} is not there`];
    return looks(seen) === looks(a) ? [] : [`post ${a.netid} shows ${looks(seen)}, not the server's ${looks(a)}`];
  });
}

export function verdict(label, faults) {
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${CASES.length} posts flinched as each tic's whole damage says, and ACS reads, sets and checks the threshold`, failed: 0 };
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 1000, ...extra }))?.actors || [];

// [Doruk-Aksoy] The hits, then each script of checks, on the machine that plays the game.
async function playAndCheck(c) {
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 10);
  const faults = [];
  for (const [number, checks] of CHECK_SCRIPTS) {
    await cap.exec(c, `set ${COUNTER_CVAR} 0`, { quietMs: 100 });
    await cap.exec(c, `puke ${number}`, { quietMs: 100 });
    await cap.waitTics(c, 3);
    faults.push(...judgeChecksCounter(checks, counterValue(await cap.exec(c, COUNTER_CVAR), COUNTER_CVAR)));
  }
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  return verdict(label, await playAndCheck(c));
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const own = verdict(`${label} on the server`, await playAndCheck(sc));
  await cap.waitTics(sc, 35);
  const server = await actorsOf(sc);
  const lines = [own.line];
  let failed = own.failed;
  for (const cl of set.clients) {
    const faults = judgeDrawn(server, drawnRows(await actorsOf(cl.c, { mirrors: 1 })));
    lines.push(faults.length ? `FAIL ${label} ${cl.role}: ${faults.join("; ")}` : `PASS ${label} ${cl.role}: draws every post as the server holds it`);
    failed += faults.length ? 1 : 0;
  }
  return { lines, failed };
}

export const SIDES = [{ name: "vk" }];
export const CONFIGS = [{ name: "level3-ping100", players: 1, observers: 1, lag: "100", serverCvars: { fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "ticpain", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
