// [MGOOOOOO] Loops that turn in the tic they make an effect, after a random jump, after a check of the server's own, by a random turn, by a user variable of the same run and by a value no client is told: exit 0 when each client's effect after the turn points as the server's own beside it, once a round, and a monster that turns its target so leaves every client's own view as it was.
//
// usage:  node scenarios/netturnruns.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { lasting } from "./netgoneturns.mjs";

// [MGOOOOOO] The effect a client makes after a turn, the server's own beside it, and the client's ahead of the turn.
export const RAY = "ZxTurnRay", RAY_SAID = "ZxTurnSaidRay", LEAD = "ZxTurnLead";
// [MGOOOOOO] A round's effects stand a step further out than the last one's, so each is told apart by how far out it is.
export const ROUNDS = 16, REST = 6, OUT = 24, STEP = 4, SLACK = 2;
// [MGOOOOOO] A monster's effect, with the server's own beside it, and then a turn of the player it targets.
export const LOOKER = "ZxTurnLooker", PUFF = "ZxTurnPuff", PUFF_SAID = "ZxTurnSaidPuff", LOOK_TICS = 35;
export const LANE_X = 256, LANE_Y = 128, LANE_DY = 256;
export const COUNT = "ZxTurnCount";

// [MGOOOOOO] Actors at rest that a script kills, whose Death makes an effect, turns and makes another, new ones whose first tic does, and ones drawn behind their turns that go a tic after the last, with the server's own beside each, how many of either, their columns and how far out their effects stand.
export const KILLED = "ZxTurnKilled", FRESH = "ZxTurnFresh", LEAVES = "ZxTurnLeaves", KILL_RAY = "ZxTurnKillRay", KILL_SAID = "ZxTurnKillSaid", KILLS = 8, KILL_TID = 50, KILL_X = 896, FRESH_X = 704, LEAVES_X = 512, KILL_DY = 96, KILL_OUT = 24, KILLED_WAYS = [0, 90];
export const COLUMNS = [["killed", KILL_X], ["new", FRESH_X], ["leaving", LEAVES_X]];
const killRay = (cls, flags) => `TNT1 A 0 A_SpawnItemEx("${cls}", ${KILL_OUT}, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION${flags})`;

const turn = (angle) => `A_SetAngle(${angle})`;
const killRays = () => KILLED_WAYS.flatMap((a) => [...(a ? [`TNT1 A 0 ${turn(`angle + ${a}`)}`] : []), killRay(KILL_SAID, ""), killRay(KILL_RAY, " | SXF_CLIENTSIDE")]);
// [MGOOOOOO] Each lane: what the run goes through between the two effects, and where it jumps, what it goes through there.
export const LANES = [
  { name: "jump", jump: "A_Jump(128, ", way: [turn("angle + 45")], other: [turn("angle - 45")] },
  { name: "straight", jump: "A_Jump(128, ", way: [turn("angle + 45")], other: [] },
  { name: "check", jump: "A_JumpIf(random(0, 1) == 1, ", way: [turn("angle + 45")], other: [turn("angle - 45")] },
  { name: "random", way: [turn("angle + random(-20, 20)")] },
  // [MGOOOOOO] The variable is also how high the effects stand, as a client is told only one its effects read.
  { name: "uservar", high: "user_turn", way: ['A_SetUserVar("user_turn", user_turn + 10)', turn("angle + user_turn")] },
  // [MGOOOOOO] One that nothing but the turn reads, set as each round rests, and an amount of an item, which no client is told of another actor.
  { name: "untold", rest: 'A_SetUserVar("user_turn", user_turn + 37)', way: [turn("user_turn")] },
  { name: "counted", rest: `A_GiveInventory("${COUNT}", 1)`, way: [turn(`37 * CountInv("${COUNT}")`)] },
  // [MGOOOOOO] One drawn between the angles it is told, so a tic or more behind them.
  { name: "blended", flag: "+INTERPOLATEANGLES", way: [turn("angle + 45")] },
  // [MGOOOOOO] One that turns each tic, two of which a client may run at once, and one that does so ahead of its effect alone.
  { name: "each", stay: 1, way: [turn("angle + 45")] },
  { name: "ahead", stay: 1, bare: true, way: [turn("angle + 45")] },
  // [MGOOOOOO] One that makes its effect on the tics between those it turns on, and one that does so drawn behind the angles it is told.
  { name: "between", stay: 1, bare: true, way: [], then: [`TNT1 A 0 ${turn("angle + 90")}`, "BAL1 A 1"] },
  { name: "trailing", flag: "+INTERPOLATEANGLES", stay: 1, bare: true, way: [], then: [`TNT1 A 0 ${turn("angle + 90")}`, "BAL1 A 1"] },
  // [MGOOOOOO] And one drawn so whose effect is that of the frame it rests in, after a check of the server's own.
  { name: "resting", flag: "+INTERPOLATEANGLES", bare: true, rests: true, jump: "A_JumpIf(random(0, 1) == 1, ", way: [turn("angle + 45")], other: [turn("angle - 45")] },
].map((l, k) => ({ ...l, actor: `ZxTurner${k}`, y: LANE_Y + LANE_DY * k }));

const spawn = (l, cls, i, flags = " | SXF_CLIENTSIDE") => `TNT1 A 0 A_SpawnItemEx("${cls}", ${OUT + STEP * i}, 0, ${l.high ?? 0}, 0, 0, 0, 0, SXF_NOCHECKPOSITION${flags})`;
const goes = (l, actions, i) => [...actions.map((a) => `TNT1 A 0 ${a}`), spawn(l, RAY_SAID, i, ""), ...(l.rests ? [] : [spawn(l, RAY, i)])];
const stays = (l, frame, i) => (l.rests ? [spawn(l, RAY, i).replace("TNT1 A 0", `${frame} ${REST}`)] : [`${frame} ${l.stay ?? REST} ${l.rest ?? ""}`.trim(), ...(l.then ?? [])]);
const rounds = (f) => Array.from({ length: ROUNDS }, (_, i) => f(i)).flat();
export const statesOf = (l) => ["Spawn:", "BAL1 A 30", "BAL1 B 5",
  ...rounds((i) => [...(l.bare ? [] : [spawn(l, LEAD, i)]), ...(l.jump ? [`TNT1 A 0 ${l.jump}"Other${i}")`] : []), ...goes(l, l.way, i), ...stays(l, "BAL1 A", i), `Round${i + 1}:`]),
  "BAL1 A -1", "Stop",
  ...(l.jump ? rounds((i) => [`Other${i}:`, ...goes(l, l.other, i), ...stays(l, "BAL1 B", i), `Goto Round${i + 1}`]) : [])];
export const DECORATE = `actor ${COUNT} : Inventory { Inventory.MaxAmount 1000 }\n` + LANES.map((l) => `actor ${l.actor}\n{\n  +NOGRAVITY\n${l.flag ? `  ${l.flag}\n` : ""}  var int user_turn;\n  States\n  {\n${statesOf(l).map((s) => `    ${s}\n`).join("")}  }\n}\n`).join("")
  + `actor ${LOOKER}\n{\n  MONSTER\n  +LOOKALLAROUND\n  States\n  {\n${["Spawn:", "BAL1 A 1 A_Look", "Loop", "See:", `BAL1 A ${LOOK_TICS}`, spawn({}, PUFF_SAID, 0, ""), spawn({}, PUFF, 0),
    "TNT1 A 0 A_SetAngle(0, 0, AAPTR_TARGET)", "BAL1 A -1", "Stop"].map((s) => `    ${s}\n`).join("")}  }\n}\n`
  + `actor ${KILLED}\n{\n  +SHOOTABLE\n  +NOBLOOD\n  Health 10\n  Radius 8\n  Height 16\n  States\n  {\n${["Spawn:", "BAL1 A -1", "Stop", "Death:", ...killRays(),
    "BAL1 B 35", "Stop"].map((s) => `    ${s}\n`).join("")}  }\n}\n`
  + `actor ${FRESH}\n{\n  +NOGRAVITY\n  States\n  {\n${["Spawn:", "TNT1 A 0", ...killRays(), "BAL1 B -1", "Stop"].map((s) => `    ${s}\n`).join("")}  }\n}\n`
  + `actor ${LEAVES}\n{\n  +NOGRAVITY\n  +INTERPOLATEANGLES\n  States\n  {\n${["Spawn:", "BAL1 A 20", killRay(KILL_SAID, ""), killRay(KILL_RAY, " | SXF_CLIENTSIDE"), `BAL1 A 1 ${turn("angle + 90")}`, killRay(KILL_SAID, ""), killRay(KILL_RAY, " | SXF_CLIENTSIDE"),
    "Stop"].map((s) => `    ${s}\n`).join("")}  }\n}\n`
  + [RAY, LEAD, PUFF, KILL_RAY].map((c) => lasting(c, true)).join("") + [RAY_SAID, PUFF_SAID, KILL_SAID].map((c) => lasting(c, false)).join("");

export function buildTurnRunsPk3() {
  const m = new UdmfMap(), height = LANE_DY * LANES.length;
  m.room(0, 0, 1024, height, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 768, y: 128, angle: 180, type: 1 });
  addPlayerStarts(m, [[768, 256], [768, 384], [768, 512]]);
  const spots = [...LANES, { actor: LOOKER, x: 512, y: 512 }];
  const start = { number: 1, type: SCRIPT.CLOSED, code: [...spots.flatMap((l, k) => [
    ...callFunc(ACSF.SpawnForced, [k, (l.x ?? LANE_X) * 65536, l.y * 65536, 32 * 65536, 0, 0]), PCD.DROP]), PCD.TERMINATE] };
  // [MGOOOOOO] Made as the map starts, so each has long rested when it is killed.
  const put = { number: 2, type: SCRIPT.OPEN, code: [...Array.from({ length: KILLS }, (_, k) => [
    ...callFunc(ACSF.SpawnForced, [spots.length, KILL_X * 65536, killY(k) * 65536, 0, KILL_TID + k, 0]), PCD.DROP]).flat(), PCD.TERMINATE] };
  const kill = { number: 3, type: SCRIPT.CLOSED, code: [...Array.from({ length: KILLS }, (_, k) => [...callSpecial(SPECIAL.Thing_Damage, [KILL_TID + k, 100, 0]),
    ...[FRESH_X, LEAVES_X].flatMap((x, i) => [...callFunc(ACSF.SpawnForced, [spots.length + 1 + i, x * 65536, killY(k) * 65536, 0, 0, 0]), PCD.DROP]), PCD.DELAYDIRECT, 5]).flat(), PCD.TERMINATE] };
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([start, put, kill], [...spots.map((l) => l.actor), KILLED, FRESH, LEAVES]) })) },
    { name: "decorate.txt", data: DECORATE }]);
}

const killY = (k) => 640 + KILL_DY * k;

// [MGOOOOOO] The ways a column's effects of one class point, by who made them.
export const killWays = (rows, cls, x) => Array.from({ length: KILLS }, (_, k) => (rows || []).filter((r) => r.c === cls && Math.hypot(r.x - x, r.y - killY(k)) < KILL_DY / 2)
  .map((r) => (Math.round((Math.atan2(r.y - killY(k), r.x - x) * 180) / Math.PI) + 360) % 360).sort((a, b) => a - b).join(" "));

// [MGOOOOOO] The killed and the new ones whose effects on a client point other ways than the server's own, or a server that made none to judge by.
export function killFaults(rows, said) {
  return COLUMNS.flatMap(([name, x]) => {
    const theirs = killWays(said, KILL_SAID, x), odd = killWays(rows, KILL_RAY, x).flatMap((w, k) => (w === theirs[k] ? [] : [`"${w}" for "${theirs[k]}"`]));
    if (theirs.some((w) => w.split(" ").length !== KILLED_WAYS.length)) return [`the ${name} ones made too few effects on the server, so nothing was judged`];
    return odd.length ? [`the effects of ${odd.length} of ${KILLS} ${name} ones point ${odd[0]} degrees`] : [];
  });
}

// [MGOOOOOO] A lane's effects of one class by the round that made them, each the way it points in degrees.
export function waysOf(rows, lane, cls) {
  const out = Array.from({ length: ROUNDS }, () => []);
  for (const r of (rows || []).filter((q) => q.c === cls)) {
    const x = r.x - LANE_X, y = r.y - lane.y, i = Math.round((Math.hypot(x, y) - OUT) / STEP);
    if (Math.abs(y) < LANE_DY / 2) out[i]?.push((Math.atan2(y, x) * 180) / Math.PI);
  }
  return out;
}

// [MGOOOOOO] The server's faults, a round with no effect of its own to judge by, or none that went a second way.
export function serverFaults(rows) {
  return LANES.flatMap((l) => {
    const ways = waysOf(rows, l, RAY_SAID), made = ways.filter((w) => w.length === 1).length;
    if (made !== ROUNDS) return [`its ${l.name} lane made an effect in ${made} of ${ROUNDS} rounds, so nothing was judged`];
    return new Set(ways.map(([a]) => Math.round(a))).size > 1 ? [] : [`its ${l.name} lane never turned, so nothing was judged`];
  });
}

const apart = (a, b) => Math.abs(((((a - b) % 360) + 540) % 360) - 180);

// [MGOOOOOO] A client's faults: rounds it made an effect in other than once, and those whose effect points off the server's way, with the most, one ahead of the turn free to take the way before it or after.
export function clientFaults(rows, said) {
  return LANES.flatMap((l) => {
    const theirs = waysOf(said, l, RAY_SAID).flat();
    return [[RAY, "after", (i) => [theirs[i]]], ...(l.bare ? [] : [[LEAD, "ahead of", (i) => [theirs[i - 1] ?? 0, theirs[i]]]])].flatMap(([cls, when, ways]) => {
      const mine = waysOf(rows, l, cls), faults = [], what = `its ${l.name} lane's effects ${when} a turn`;
      const odd = mine.flatMap((w, i) => (w.length === 1 ? [] : [`${w.length} in round ${i + 1}`]));
      if (odd.length) faults.push(`${what} are ${odd.join(", ")}, not 1`);
      const off = mine.flatMap((w, i) => w.map((a) => Math.min(...ways(i).map((b) => apart(a, b))))).filter((d) => d > SLACK);
      if (off.length) faults.push(`${what} point off the server's way in ${off.length} of ${ROUNDS} rounds, by up to ${Math.max(...off).toFixed(0)} degrees, not 0`);
      return faults;
    });
  });
}

// [MGOOOOOO] A client's faults over the monster: its effect made other than once, and the client's own view turned, which no player here does and the server tells nobody.
export function viewFaults(before, after, player) {
  const [was, is] = [before, after].map((rows) => (rows || []).find((r) => r.player === player)?.angle), puffs = (after || []).filter((r) => r.c === PUFF).length;
  return [...(puffs === 1 ? [] : [`it made ${puffs} of the monster's effects, not 1`]),
    ...(is === was ? [] : [`its own view went from ${was} to ${is} degrees when the monster turned its target, and should stay`])];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, read = (m) => actorRows(m.c, { all: true });
  await cap.waitTics(sc, 35);
  const before = await Promise.all(set.clients.map(read));
  await cap.exec(sc, "puke 1; puke 3", { quietMs: 100 });
  await cap.waitTics(sc, 35 + ROUNDS * REST + 70);
  const said = await read(set.server), faults = serverFaults(said).map((f) => `${who(set.server)}: ${f}`);
  if (!said.some((r) => r.c === PUFF_SAID)) faults.push(`${who(set.server)}: its monster saw nobody, so no view was judged`);
  for (const [i, m] of set.clients.entries()) {
    const rows = await read(m);
    faults.push(...[...clientFaults(rows, said), ...killFaults(rows, said), ...viewFaults(before[i], rows, m.player)].map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, `each client's effect after a turn points as the server's in ${ROUNDS} rounds of ${LANES.map((l) => l.name).join(", ")}, and its own view stays`);
}

export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  // [MGOOOOOO] Packets that come two and more at once.
  { name: "snap3jitter", players: 1, observers: 1, lag: "100", jitter: "60,60", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netturnruns", wad: buildTurnRunsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
