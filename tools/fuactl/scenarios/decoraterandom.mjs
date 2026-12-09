// [Doruk-Aksoy] crandom (features/decorate-uzdoom, uzdoom@597b06ae52): DECORATE's crandom, cfrandom, crandom2, crandompick and cfrandompick, each within its range
// [Doruk-Aksoy] and reaching both ends, on client streams that never move the playsim's stream of the same name, that repeat with the seed and survive a save,
// [Doruk-Aksoy] and that a client-side actor draws on every client; UZDoom's build judges what both engines have.
//
// usage:  node scenarios/decoraterandom.mjs [--uzdoom]   (--uzdoom runs the shared checks in a UZDoom build, judged by its log)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import zlib from "node:zlib";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const NUM = { range: 20500, cs: 20501, seq: 20502 };
// [Doruk-Aksoy] ISO is drawn only by crandom, so the playsim's stream of that name must stay as seeded; CTL is the playsim's own, which must move.
export const ISO = "ZxIso", CTL = "ZxIsoCtl", SEQ = "ZxSeq", ROUNDS = 64, SEED = 4242, SETTLE_TICS = 2 * ROUNDS + 20;
// [Doruk-Aksoy] The index a stream holds from its seeding until its first draw, SFMT::N32 at MEXP 607 (sfmt/SFMT-params.h).
export const UNTOUCHED = 20;
// [Doruk-Aksoy] The dumps a judge compares are DUMP_GAP tics apart.
export const SEQ_DRAWS = 3, DUMP_GAP = 35;

const actor = (head, props, states) => [`actor ${head}`, "{", ...props.map((p) => `\t${p}`), "\tStates", "\t{", ...states.map((s) => (s.endsWith(":") ? `\t${s}` : `\t\t${s}`)), "\t}", "}"];
const fail = (cond) => `TNT1 A 0 A_JumpIf(${cond}, "Failed")`;
const setInt = (expr) => `TNT1 A 0 A_SetUserVar("user_v", ${expr})`;
const setFloat = (expr) => `TNT1 A 0 A_SetUserVarFloat("user_f", ${expr})`;
const marker = (name, cs) => actor(name, [...(cs ? ["+CLIENTSIDE"] : []), "+NOGRAVITY", "+NOINTERACTION"], ["Spawn:", "TNT1 A -1", "Stop"]);
const spawnMarker = (name) => `TNT1 A 0 A_SpawnItemEx("${name}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)`;

// [Doruk-Aksoy] One round's draws, each checked against its range; withFua adds what only ours gets right (cfrandompick a float) or allows (crandom a constant's name).
export function roundStates({ withFua = true } = {}) {
  return [
    setInt("crandom(3, 5)"), fail("user_v < 3 || user_v > 5"),
    "TNT1 A 0 A_JumpIf(user_v != 3, 2)", 'TNT1 A 0 A_SetUserVar("user_lo", 1)', "TNT1 A 0 A_JumpIf(user_v != 5, 2)", 'TNT1 A 0 A_SetUserVar("user_hi", 1)',
    setInt(`CRandom[${ISO}](0, 255)`), fail("user_v < 0 || user_v > 255"),
    setFloat("cfrandom(0.5, 0.75)"), fail("user_f < 0.5 || user_f > 0.75"),
    setFloat(`cfrandom[${ISO}](-2, -1)`), fail("user_f < -2 || user_f > -1"),
    setInt("crandom2(3)"), fail("user_v < -3 || user_v > 3"),
    setInt(`crandom2[${ISO}]()`), fail("user_v < -255 || user_v > 255"),
    setInt("crandompick(2, 4, 6)"), fail("user_v != 2 && user_v != 4 && user_v != 6"),
    setInt(`crandompick[${ISO}](7)`), fail("user_v != 7"),
    setInt("cfrandompick(1, 2)"), fail("user_v != 1 && user_v != 2"),
    ...(withFua ? [setFloat("cfrandompick(0.25, 0.5)"), fail("user_f != 0.25 && user_f != 0.5"), fail("crandom != 3")] : []),
  ];
}

// [Doruk-Aksoy] An actor running ROUNDS rounds a tic apart, crandom(3, 5) having to reach both 3 and 5, then logging its verdict, leaving a marker and
// [Doruk-Aksoy] drawing on ISO's client stream (and CTL's playsim one) each tic from then on, so two dumps apart must show CTL moved and ISO not.
function rangeActor(head, id, props, { withFua, playsim }) {
  const cs = props.includes("+CLIENTSIDE");
  return actor(head, [...props, "+NOGRAVITY", "+NOINTERACTION", "var int user_v;", "var int user_i;", "var int user_lo;", "var int user_hi;", "var float user_f;"], [
    "Spawn:", "TNT1 A 2",
    "Round:", ...roundStates({ withFua }), ...(playsim ? [setInt(`random[${CTL}](0, 255)`)] : []),
    'TNT1 A 1 A_SetUserVar("user_i", user_i + 1)', `TNT1 A 0 A_JumpIf(user_i < ${ROUNDS}, "Round")`,
    fail("!user_lo || !user_hi"),
    `TNT1 A 0 A_Log("zxrand ${id} pass")`, spawnMarker(`ZxRand${cs ? "Cs" : ""}Pass`),
    "Draw:", setInt(`crandom[${ISO}](0, 255)`), `TNT1 A 1 A_SetUserVar("user_v", ${playsim ? `random[${CTL}](0, 255)` : "0"})`, "Loop",
    "Failed:", `TNT1 A 0 A_Log("zxrand ${id} fail")`, spawnMarker(`ZxRand${cs ? "Cs" : ""}Fail`), "TNT1 A -1", "Stop",
    // [Doruk-Aksoy] Never reached: names the playsim's own stream ISO, so the judge can see it untouched.
    "Unused:", `TNT1 A 0 A_JumpIf(random[${ISO}](0, 1) > 1, "Unused")`, "Stop",
  ]);
}

// [Doruk-Aksoy] Logs SEQ_DRAWS of crandom[SEQ] between two markers, so the same seed must log the same values.
const seqActor = () => actor(`ZxRandSeq ${NUM.seq}`, ["+NOGRAVITY", "+NOINTERACTION"],
  ["Spawn:", "TNT1 A 2", 'TNT1 A 0 A_Log("zxseq begin")', ...Array.from({ length: SEQ_DRAWS }, () => `TNT1 A 0 A_LogInt(crandom[${SEQ}](0, 1000000))`),
    'TNT1 A 0 A_Log("zxseq end")', "TNT1 A -1", "Stop"]);

export function buildDecorate({ withFua = true } = {}) {
  return [
    ...(withFua ? ["const int crandom = 3;"] : []),
    ...marker("ZxRandPass", false), ...marker("ZxRandFail", false), ...marker("ZxRandCsPass", true), ...marker("ZxRandCsFail", true),
    ...rangeActor(`ZxRandRange ${NUM.range}`, "range", [], { withFua, playsim: true }),
    ...rangeActor(`ZxRandCs ${NUM.cs}`, "cs", ["+CLIENTSIDE"], { withFua, playsim: false }),
    ...seqActor(),
  ].join("\n") + "\n";
}

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 256, y: 640, type: NUM.range });
  m.thing({ x: 512, y: 640, type: NUM.cs });
  m.thing({ x: 768, y: 640, type: NUM.seq });
  return m;
}

export const buildPk3 = ({ withFua = true } = {}) => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
  { name: "decorate.txt", data: buildDecorate({ withFua }) },
]);

// [Doruk-Aksoy] What is wrong with a log's range verdicts: each of `ids` must log exactly `times` passes and no fail.
export function judgeRangeLog(log, { ids = ["range", "cs"], times = 1 } = {}) {
  const text = String(log);
  return ids.flatMap((id) => {
    const passes = (text.match(new RegExp(`zxrand ${id} pass`, "g")) || []).length;
    if (new RegExp(`zxrand ${id} fail`).test(text)) return [`${id} logged a draw out of range, or crandom(3, 5) never reached an end`];
    return passes === times ? [] : [`${id} logged ${passes} passes, not ${times}`];
  });
}

// [Doruk-Aksoy] Each block of crandom[SEQ] values a log holds, in order.
export function seqBlocks(log) {
  return [...String(log).replace(/\x1c./g, "").matchAll(/zxseq begin\r?\n([\s\S]*?)zxseq end/g)]
    .map((m) => m[1].split(/\r?\n/).map((l) => l.trim()).filter((l) => /^-?\d+$/.test(l)).map(Number));
}

// [Doruk-Aksoy] What is wrong with the seed runs: the last two blocks, each after `rngseed SEED`, must hold SEQ_DRAWS values within range and match.
export function judgeSeq(blocks) {
  if (blocks.length < 2) return [`${blocks.length} crandom sequences logged, not two after the seed`];
  const [a, b] = blocks.slice(-2);
  const faults = [];
  for (const block of [a, b]) {
    if (block.length !== SEQ_DRAWS || block.some((v) => v < 0 || v > 1000000)) faults.push(`a sequence logged ${JSON.stringify(block)}`);
  }
  if (JSON.stringify(a) !== JSON.stringify(b)) faults.push(`the same seed gave ${JSON.stringify(a)} then ${JSON.stringify(b)}`);
  if (new Set(a).size === 1) faults.push(`crandom repeated one value ${a[0]}`);
  return faults;
}

// [Doruk-Aksoy] The playsim stream a name gives, as sim.rngdump lists it (CalcCRC32 is zlib's CRC-32).
export const streamOf = (dump, name) => (dump?.rngs || []).find((r) => r.c === zlib.crc32(name));

// [Doruk-Aksoy] What is wrong with one machine's playsim streams across two dumps DUMP_GAP tics apart: ISO must hold its seeded index and state
// [Doruk-Aksoy] in both, as crandom[ISO] draws each tic, and CTL, where the playsim draws it each tic, must have moved.
export function judgeStreams(first, last, { playsimDrew = true } = {}) {
  const faults = [];
  const [isoA, isoB] = [streamOf(first, ISO), streamOf(last, ISO)];
  if (!isoA || !isoB) faults.push(`no playsim stream ${ISO}`);
  else if (isoA.i !== UNTOUCHED || isoA.i !== isoB.i || isoA.u !== isoB.u) faults.push(`crandom[${ISO}] moved the playsim's ${ISO} (index ${isoA.i} then ${isoB.i})`);
  const [ctlA, ctlB] = [streamOf(first, CTL), streamOf(last, CTL)];
  if (playsimDrew && (!ctlA || !ctlB || (ctlA.i === ctlB.i && ctlA.u === ctlB.u))) faults.push(`the playsim's own ${CTL} never moved, so the judge sees no draw`);
  return faults;
}

const readLog = (f) => (f && fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");
const logOf = (inst) => readLog(inst.log) + "\n" + readLog(inst.stdioLog);
const rows = async (c) => (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
const dumpOf = (c) => c.rpc("sim.rngdump");

async function seedTwice(c) {
  for (let i = 0; i < 2; i++) {
    await cap.exec(c, `rngseed set ${SEED}`, { quietMs: 60 });
    await cap.exec(c, "map MAP01", { quietMs: 300 });
    await cap.waitInLevel(c);
    await cap.waitTics(c, SETTLE_TICS);
  }
}

// [Doruk-Aksoy] Two dumps DUMP_GAP tics apart.
async function twoDumps(c) {
  const first = await dumpOf(c);
  await cap.waitTics(c, DUMP_GAP);
  return [first, await dumpOf(c)];
}

// [Doruk-Aksoy] After a save and its load, ISO is still as seeded and a new range actor still passes.
async function saveFaults(c, inst) {
  const file = path.join(os.tmpdir(), `decoraterandom-${inst.port || process.pid}.zds`).replace(/\\/g, "/");
  await cap.exec(c, `save "${file}"`, { quietMs: 600 });
  await cap.exec(c, `load "${file}"`, { quietMs: 600 });
  await cap.waitInLevel(c);
  fs.rmSync(file, { force: true });
  const faults = judgeStreams(...(await twoDumps(c))).map((f) => `after the load: ${f}`);
  await cap.exec(c, "summon ZxRandRange", { quietMs: 60 });
  await cap.waitTics(c, SETTLE_TICS);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeRangeLog(logOf(inst));
  faults.push(...judgeStreams(...(await twoDumps(c))));
  await seedTwice(c);
  faults.push(...judgeSeq(seqBlocks(logOf(inst))));
  faults.push(...(await saveFaults(c, inst)));
  // [Doruk-Aksoy] Three maps (the launch's and two seeded) each ran both range actors, and the summon after the load one more range actor.
  faults.push(...judgeRangeLog(logOf(inst), { ids: ["range"], times: 4 }), ...judgeRangeLog(logOf(inst), { ids: ["cs"], times: 3 }));
  return result(label, faults, `every crandom draw in range across ${ROUNDS} rounds, the playsim's streams untouched by it, the seed repeating it, and a save keeping it so`);
}

// [Doruk-Aksoy] What is wrong with one machine's markers: the world's range actor passed everywhere, and a client-side one on every client but never the server.
export function netFaults(who, list, { server }) {
  const has = (cls) => list.some((a) => a.c === cls);
  const faults = [];
  if (!has("ZxRandPass") || has("ZxRandFail")) faults.push(`${who} holds ${has("ZxRandFail") ? "the range actor's fail" : "no range pass"}`);
  if (server && (has("ZxRandCsPass") || has("ZxRandCsFail"))) faults.push(`${who} holds a client-side marker`);
  if (!server && (!has("ZxRandCsPass") || has("ZxRandCsFail"))) faults.push(`${who} holds ${has("ZxRandCsFail") ? "the client-side actor's fail" : "no client-side pass"}`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, SETTLE_TICS);
  for (const m of set.clients) await cap.waitTics(m.c, 10);
  const machines = [["the server", sc, true], ...set.clients.map((m) => [`the ${m.role}`, m.c, false])];
  const firsts = await Promise.all(machines.map(([, c]) => dumpOf(c)));
  await cap.waitTics(sc, DUMP_GAP);
  const faults = [];
  for (const [i, [who, c, server]] of machines.entries()) {
    faults.push(...netFaults(who, await rows(c), { server }));
    faults.push(...judgeStreams(firsts[i], await dumpOf(c), { playsimDrew: server }).map((f) => `${who}: ${f}`));
  }
  return result(label, faults, "the server's range actor passes everywhere, every client's own client-side one too, and no machine's playsim stream moves for crandom");
}

// [Doruk-Aksoy] UZDoom: the launch's range actors, then the seed twice.
export const uzdoomChain = () => [`wait ${SETTLE_TICS}`, ...Array.from({ length: 2 }, () => [`rngseed set ${SEED}`, "map MAP01", "wait 20"]).flat(), "quit"].join(";");
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoraterandom-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decoraterandom-uz.pk3");
  fs.writeFileSync(file, buildPk3({ withFua: false }));
  const log = run({ pk3: file, map: "MAP01", chain: uzdoomChain(), dir: path.join(dir, "run"), timeoutMs: 90000 });
  fs.writeFileSync(path.join(dir, "uzdoom-log.txt"), String(log));
  return result("uzdoom", [...judgeRangeLog(log), ...judgeSeq(seqBlocks(log))], "UZDoom's crandom family stays in range and repeats with the seed");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decoraterandom", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
