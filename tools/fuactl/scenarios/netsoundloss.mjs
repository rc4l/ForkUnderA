// [Kaori-Chani] The reliable channel under loss: for about 30 s shooters fire at targets that take
// pain, victims die one by one and a hummer's loop starts and stops, at level 3 with 100 ms of ping
// and 20 of jitter, at 0, 2 and 5% loss; each client reports how long its reliable packets waited
// and the sounds they held, which the reader compares. Fails only on a missing line, nothing sent,
// or a client not running at the conditions set.
//
// usage:  node scenarios/netsoundloss.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const SHOOTER_ED = 20496, TARGET_ED = 20497, VICTIM_ED = 20498, HUMMER_ED = 20499;
export const SHOOTER_TID = 81, HUMMER_TID = 82, VICTIM_TID = 91;
export const HUM = "zx/losshum", MUTED = { snd_sfxvolume: 0 };
// [Kaori-Chani] The link each client runs at once joined: 100 ms of ping, 20 of jitter.
export const PING = 100, JITTER = 20, LOSSES = [0, 2, 5];
// [Kaori-Chani] Four lanes, each a shooter firing east at a target; victims and the hummer between.
export const LANES = [128, 192, 576, 640], SHOOTER_X = 384, TARGET_X = 768;
export const VICTIMS = [0, 1, 2, 3, 4, 5, 6, 7]
  .map((i) => [256 + (i % 4) * 64, 352 + (i >> 2) * 64]);
export const HUMMER_SPOT = [512, 384], PLAYER_START = [128, 384], OTHER_STARTS = [[128, 512]];
// [Kaori-Chani] A death every DEATH_TICS, the counted window, and the most a report is waited for.
export const DEATH_TICS = 140, WINDOW_TICS = 1050, SETTLE_TICS = 70;
const MORE = 350;

// [Kaori-Chani] Shooters fire one-shots (the attack and the missile's launch and death), targets
// take pain on every hit, victims scream as they die, and the hummer loops and stops on CHAN_BODY.
export const DECORATE = `
Actor ZxLossShooter : SwitchableDecoration ${SHOOTER_ED}
{
  Radius 16
  Height 56
  +SOLID
  States
  {
  Spawn:
    POSS A -1
    Stop
  Active:
    POSS E 6 A_PlaySound("grunt/attack", CHAN_WEAPON)
    POSS F 12 A_SpawnProjectile("ZxLossShot", 32, 0, 0, CMF_AIMDIRECTION)
    Loop
  }
}

Actor ZxLossShot
{
  Projectile
  Radius 6
  Height 8
  Speed 20
  Damage 1
  SeeSound "imp/attack"
  DeathSound "imp/shotx"
  States
  {
  Spawn:
    BAL1 AB 4
    Loop
  Death:
    BAL1 CDE 4
    Stop
  }
}

Actor ZxLossTarget ${TARGET_ED}
{
  Health 1000000
  Radius 20
  Height 56
  Mass 100000
  PainChance 255
  PainSound "imp/pain"
  +SHOOTABLE
  +SOLID
  +NOBLOOD
  States
  {
  Spawn:
    TROO A -1
    Stop
  Pain:
    TROO H 4 A_Pain
    Goto Spawn
  }
}

Actor ZxLossVictim ${VICTIM_ED}
{
  Health 1
  Radius 16
  Height 56
  +SHOOTABLE
  +SOLID
  DeathSound "imp/death"
  States
  {
  Spawn:
    TROO A -1
    Stop
  Death:
    TROO I 8 A_Scream
    TROO J -1
    Stop
  }
}

Actor ZxLossHummer : SwitchableDecoration ${HUMMER_ED}
{
  +NOINTERACTION
  RenderStyle None
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  Active:
    TNT1 A 70 A_PlaySound("${HUM}", CHAN_BODY, 1.0, true)
    TNT1 A 70 A_StopSound(CHAN_BODY)
    Loop
  }
}
`;

export const SNDINFO = `${HUM} zxlhum\n`;

// [Kaori-Chani] Puked on the server: the shooters and the hummer start, then a victim dies every
// DEATH_TICS.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [
    ...callSpecial(SPECIAL.Thing_Activate, [SHOOTER_TID]),
    ...callSpecial(SPECIAL.Thing_Activate, [HUMMER_TID]),
    ...VICTIMS.flatMap((_, i) => [PCD.DELAYDIRECT, DEATH_TICS,
      ...callSpecial(SPECIAL.Thing_Damage, [VICTIM_TID + i, 1000, 0])]),
    PCD.TERMINATE] },
];

export function buildLossMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: PLAYER_START[0], y: PLAYER_START[1], angle: 0, type: 1 });
  addPlayerStarts(m, OTHER_STARTS);
  for (const y of LANES) {
    m.thing({ x: SHOOTER_X, y, angle: 0, type: SHOOTER_ED, id: SHOOTER_TID });
    m.thing({ x: TARGET_X, y, angle: 180, type: TARGET_ED });
  }
  VICTIMS.forEach(([x, y], i) => m.thing({ x, y, angle: 0, type: VICTIM_ED, id: VICTIM_TID + i }));
  m.thing({ x: HUMMER_SPOT[0], y: HUMMER_SPOT[1], angle: 0, type: HUMMER_ED, id: HUMMER_TID });
  return m;
}

export function buildLossPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildLossMap(), { behavior })) },
    { name: "sounds/zxlhum.wav", data: silentWav(2) },
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") },
    { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
  ]);
}

// [Kaori-Chani] The fake link's settings, as set after the join and as each client reads back.
export const linkCvars = (loss) => ({ fua_net_fakeping: PING, fua_net_fakejitter: JITTER,
  fua_net_fakeloss: loss });

// [Kaori-Chani] A client's faults for its link: a setting it did not echo, or one off what was set.
export function linkFaults(name, want, got) {
  return Object.entries(want).flatMap(([cvar, v]) => {
    if (got[cvar] == null) return [`${name} did not echo ${cvar}`];
    return Number(got[cvar]) === v ? [] : [`${name} runs ${cvar} at ${got[cvar]}, not ${v}`];
  });
}

const all = (log, re) => [...String(log).matchAll(re)];

// [Kaori-Chani] A client's hold lines over the run: packets, holds, the wait and the longest, the
// time held over the window's, and each sound kind's counts and waits (p50 and p95 from the window
// that held the most); null where no hold line printed.
export function clientHolds(log) {
  const lines = all(log, new RegExp(String.raw`\[snap\] reliable holds: (\d+) of (\d+) packets `
    + String.raw`held, (\d+) ms in all, longest (\d+) ms \| held ([\d.]+)% of (\d+) ms`, "g"));
  const kinds = all(log, /\[snap\] held sounds: (.*)/g);
  if (!lines.length || !kinds.length) return null;
  const n = (m, i) => Number(m[i]);
  const out = { holds: 0, packets: 0, heldMS: 0, longestMS: 0, holdingMS: 0, windowMS: 0,
    sounds: {} };
  for (const m of lines) {
    out.holds += n(m, 1); out.packets += n(m, 2); out.heldMS += n(m, 3);
    out.longestMS = Math.max(out.longestMS, n(m, 4));
    out.holdingMS += n(m, 5) * n(m, 6) / 100; out.windowMS += n(m, 6);
  }
  const kindRe = new RegExp(String.raw`(one-shots|loop starts|stops|volume and pitch) (\d+) of `
    + String.raw`(\d+) \(p50 (\d+), p95 (\d+), max (\d+) ms\)`, "g");
  for (const line of kinds) {
    for (const k of line[1].matchAll(kindRe)) {
      const s = out.sounds[k[1]] ||= { held: 0, parsed: 0, p50: 0, p95: 0, max: 0, most: -1 };
      const held = Number(k[2]);
      s.held += held; s.parsed += Number(k[3]); s.max = Math.max(s.max, Number(k[6]));
      if (held > s.most) { s.most = held; s.p50 = Number(k[4]); s.p95 = Number(k[5]); }
    }
  }
  out.share = out.windowMS > 0 ? (100 * out.holdingMS) / out.windowMS : 0;
  const cu = all(log, /catch-up (\d+) tics, (\d+) sounds held back/g);
  out.catchUpHeld = cu.reduce((t, m) => t + Number(m[2]), 0);
  const ids = all(log, /\[snap\] sound ids: table ([^(|]*?) ?\(/g);
  out.table = ids.length ? ids.at(-1)[1] : "none";
  return out;
}

// [Kaori-Chani] The server's sound lines over the run: sent, by id and by name, the clients whose
// table DIFFERs, and the reliable packets it resent; null where no sound events line printed.
export function serverSounds(log) {
  const ev = all(log, /\[snap\] sound events: (\d+) sent/g);
  if (!ev.length) return null;
  const sum = (ms, i) => ms.reduce((t, m) => t + Number(m[i]), 0);
  const ids = all(log, /\[snap\] sound ids: (\d+) by id, (\d+) by name .*?(\d+) DIFFER/g);
  const resent = all(log, /RESENT [\d.]+ kB\/s \((\d+) packets\)/g);
  return { sent: sum(ev, 1), byId: sum(ids, 1), byName: sum(ids, 2),
    differ: ids.length ? Math.max(...ids.map((m) => Number(m[3]))) : 0, resent: sum(resent, 1) };
}

// [Kaori-Chani] The run's faults: no sound line on the server or none sent, or a client with no
// hold lines; the figures are the reader's.
export function lossFaults(server, clients) {
  const faults = [];
  if (!server) faults.push("the server printed no sound events line");
  else if (!(server.sent > 0)) faults.push("the server sent no sounds in the window");
  for (const [name, c] of clients)
    if (!c) faults.push(`${name} printed no reliable holds or held sounds line`);
  return faults;
}

const kindText = (s) => (s ? `${s.held} of ${s.parsed} held (p50 ${s.p50}, p95 ${s.p95}, `
  + `max ${s.max} ms)` : "none");

// [Kaori-Chani] The PASS line's figures, the server's then each client's.
export function lossText(loss, server, clients) {
  const s = `loss ${loss}%: server sent ${server.sent} (${server.byId} by id, ${server.byName} `
    + `by name, ${server.differ} client(s) DIFFER), resent ${server.resent} packet(s)`;
  const c = clients.map(([name, x, link]) => `${name} at ping ${link.fua_net_fakeping}, jitter `
    + `${link.fua_net_fakejitter}, loss ${link.fua_net_fakeloss}: ${x.holds} of ${x.packets} `
    + `packets held, ${x.heldMS} ms in all, longest ${x.longestMS} ms, held `
    + `${x.share.toFixed(1)}% of ${x.windowMS} ms; one-shots ${kindText(x.sounds["one-shots"])}; `
    + `loop starts ${kindText(x.sounds["loop starts"])}; stops ${kindText(x.sounds.stops)}; `
    + `volume and pitch ${kindText(x.sounds["volume and pitch"])}; catch-up held `
    + `${x.catchUpHeld}; table ${x.table}`);
  return [s, ...c].join(" | ");
}

// [Kaori-Chani] A report on every machine, waited for, so the counts before it are cleared.
async function reportNow(set, machines, command) {
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of machines) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => machines.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
}

// [Kaori-Chani] A client's link set now it has read the server's sv_cheats, which holds these
// dev-mode settings at their defaults through the connect, then each read back.
async function setLink(m, want) {
  for (const [cvar, v] of Object.entries(want))
    await cap.exec(m.c, `${cvar} ${v}`, { quietMs: 120 });
  const got = {};
  for (const cvar of Object.keys(want)) {
    const from = readEngineLog(m.inst).length;
    const said = await cap.exec(m.c, cvar, { quietMs: 300 });
    got[cvar] = cap.echoedCvar(said, cvar)
      ?? cap.echoedCvar(readEngineLog(m.inst).slice(from), cvar);
  }
  return got;
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const machines = [set.server, ...set.clients];
  const want = linkCvars(config.linkLoss);
  const links = [];
  for (const m of set.clients) links.push(await setLink(m, want));
  const linkBad = set.clients.flatMap((m, k) => linkFaults(who(m), want, links[k]));
  await cap.waitTics(sc, SETTLE_TICS);
  await reportNow(set, machines, "fua_snap_stats 1");
  for (const m of machines) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  const before = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, WINDOW_TICS);
  await reportNow(set, machines, "fua_snap_stats 1");
  const slice = (m) => readEngineLog(m.inst).slice(before.get(m));
  const server = serverSounds(slice(set.server));
  const clients = set.clients.map((m, k) => [who(m), clientHolds(slice(m)), links[k]]);
  for (const m of machines) await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 120 });
  const faults = [...linkBad, ...lossFaults(server, clients)];
  return result(label, faults, faults.length ? "" : lossText(config.linkLoss, server, clients));
}

// [Kaori-Chani] Level 3, a player and an observer, at each loss; the link is set after the join,
// so the field is not the template's own loss, which it would set at launch.
export const CONFIGS = LOSSES.map((loss) => ({
  name: `loss${loss}`, linkLoss: loss, players: 1, observers: 1, clientCvars: MUTED,
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 },
}));

runScenarioIfMain(import.meta.url, () => ({ name: "netsoundloss", wad: buildLossPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
