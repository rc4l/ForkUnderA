// [Doruk-Aksoy] fua_HoldActor, fua_GetActorHold, fua_GetStateSprite and fua_GetStateFrame (features/actor-hold) in single player, judged tic by tic: exit 0 when a held actor keeps its frame, spot and angle for exactly its tics and
// [Doruk-Aksoy] goes on where it was, still falls, slides, is hurt, dies, morphs and is raised, explodes where it hits something, is picked up, feels no pain, fires a held attack once, wears the pose a state gives it, and keeps its hold over a time freeze and a savegame.
//
// usage:  node scenarios/actorhold.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { actorRows, result } from "../src/netacs.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

export const HOLD = 70, PLAYER_TID = 50;
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const PITCH = [448, 576], PER_ROW = 8, SIZE = [384, 512];
const BALL = "ZxHoldBall";

const monster = (flags, states) => ({ flags, states });
const CLOCK = "  Spawn:\n    POSS A 5\n    POSS B 5\n    POSS C 5\n    POSS D 5\n    Loop\n";
// [Doruk-Aksoy] Frames of three and a half tics, whose round of 14 fits a hold five times, on actors that start alike, as a set state keeps the half tic a random start left.
const HALVES = CLOCK.replace(/ 5\n/g, " 3.5\n");
const STAND = "  Spawn:\n    POSS A -1\n    Stop\n";
const PAIN = "  Pain:\n    POSS G 3\n    POSS G 3 A_Pain\n    Goto See\n";
const WALK = "  See:\n    TROO AABBCCDD 1 A_Chase\n    Loop\n";
const FLY = (death) => `  Spawn:\n    BAL1 AB 4\n    Loop\n  Death:\n    BAL1 C ${death}\n    BAL1 DE ${death}\n    Stop\n`;
const ATTACK = `  Missile:\n    TROO E 4\n    TROO F 4\n    TROO G 4 A_SpawnItemEx("${BALL}", 0, 0, 32)\n    Goto Spawn\n`;
// [Doruk-Aksoy] Each cell's actor in the fixture's order, one class each, its number its place; a cell with none leaves its spawn to the script.
export const CELLS = [
  { name: "ruler", ...monster("", CLOCK) },
  { name: "long", ...monster("", CLOCK) },
  { name: "shorter", ...monster("", CLOCK) },
  { name: "forever", ...monster("", CLOCK) },
  { name: "walker", target: 380, ...monster("", STAND + WALK) },
  { name: "shooter", ...monster("", STAND + ATTACK) },
  { name: "posed", ...monster("", STAND + ATTACK + PAIN) },
  { name: "faller", spawned: "ZxHoldFaller", target: 200, ...monster("", CLOCK) },
  { name: "slider", ...monster("", CLOCK) },
  { name: "riser", ...monster("", CLOCK) },
  { name: "pain", target: 380, ...monster("PainChance 256", STAND + WALK + PAIN) },
  { name: "killed", target: 380, ...monster("Health 100", `${STAND}${WALK}  Death:\n    TROO I 3\n    TROO J 3\n    TROO K 3 A_NoBlocking\n    TROO L -1\n    Stop\n  Raise:\n    TROO K 2\n    TROO J 2\n    Goto See\n`) },
  { name: "caco", target: 200, targetZ: 160, ...monster("+FLOAT +NOGRAVITY", `${STAND}  See:\n    HEAD A 3 A_Chase\n    Loop\n`), see: true },
  { name: "corpse", ...monster("Health 10", `${STAND}  Death:\n    POSS H 2\n    POSS L -1\n    Stop\n`) },
  { name: "demon", ed: 3002 },
  { name: "latepain", ...monster("", `${CLOCK}  Pain:\n    TNT1 A 0\n    TNT1 A 4\n    TROO H 0\n    "####" "#" 3\n    ZZQX A 3\n    SARG C 6\n    Goto Spawn\n  Pain.Fire:\n    TNT1 A 5\n    Goto Pain\n`) },
  { name: "nopain", ...monster("+NOPAIN", `${CLOCK}  See:\n    SARG A 5\n    Loop\n${PAIN}`) },
  { name: "painless", ...monster("", CLOCK) },
  { name: "keeps", ...monster("", `${CLOCK}  Pain:\n    "####" H 6\n    Goto Spawn\n`) },
  { name: "state", ...monster("", `${CLOCK}${PAIN}  Special:\n    TROO A 9 A_SpawnItemEx("${BALL}", 0, 0, 32)\n    TROO B 9 A_SpawnItemEx("${BALL}", 0, 0, 32)\n    Goto Spawn\n`) },
  { name: "soul", target: 380, ...monster("+FLOAT +NOGRAVITY +MISSILEMORE Speed 8", `${STAND}  See:\n    SKUL A 2 A_Chase("", "")\n    Loop\n  Charge:\n    SKUL C 10 A_FaceTarget\n    SKUL D 4 A_SkullAttack(3)\n    SKUL C 4\n    SKUL D 4\n    Goto Charge+2\n`) },
  { name: "move", target: 380, ...monster("+FUA_RECORDSTATEBITS +MISSILEEVENMORE", `${STAND}  See:\n    TROO A 2 A_Chase\n    Loop\n  Missile:\n    TROO E 10\n    TROO F 5\n    Goto See\n`) },
  { name: "sleeper", target: 380, ...monster("+DONTTHRUST PainChance 0", `  Spawn:\n    POSS AB 10 A_Look\n    Loop\n${WALK}`) },
  { name: "dart", projectile: true, ...monster("", "  Spawn:\n    BAL1 A 2\n    BAL1 B 2\n    Loop\n") },
  { name: "wound", ...monster("Health 100 WoundHealth 50 PainChance 256", `${CLOCK}${PAIN}  Wound:\n    TROO H 5\n    Goto Spawn\n`) },
  { name: "morph", ...monster("", CLOCK) },
  { name: "frozen", ...monster("", CLOCK) },
  { name: "saved", ...monster("", CLOCK + PAIN) },
  { name: "reheld", ...monster("", CLOCK + PAIN) },
  { name: "bolt", projectile: "bolt", ...monster("", FLY(5)) },
  { name: "boltever", projectile: "bolt", ...monster("", FLY(5)) },
  { name: "dartever", projectile: true, ...monster("", FLY(5)) },
  { name: "bouncer", projectile: "bolt", ...monster("BounceType Heretic", FLY(5)) },
  { name: "freebolt", projectile: "bolt", ...monster("", FLY(5)) },
  { name: "freedart", projectile: true, ...monster("", FLY(5)) },
  { name: "freebouncer", projectile: "bolt", ...monster("BounceType Heretic", FLY(5)) },
  { name: "half", ...monster("+SYNCHRONIZED", HALVES) },
  { name: "freehalf", ...monster("+SYNCHRONIZED", HALVES) },
].map((cell, k) => ({ ...cell, k, tid: 100 + k, cls: cell.spawned || `ZxHold${k}`, ed: cell.ed || 20700 + k }));
const cellOf = (name) => CELLS.find((c) => c.name === name);

const actor = (c) => `actor ${c.cls}${c.projectile === true ? " : FastProjectile" : ""} ${c.spawned ? "" : c.ed}\n{\n  Radius ${c.projectile ? 8 : 20}\n  Height ${c.projectile ? 8 : 56}\n  ${c.projectile ? `Speed 2${c.projectile === "bolt" ? "\n  Projectile" : ""}` : "Health 1000\n  Speed 4\n  Mass 100\n  Monster\n  -COUNTKILL"}\n  ${c.flags}\n  states\n  {\n${c.states}  }\n}\n`;
export const DECORATE = CELLS.filter((c) => c.states).map(actor).join("") + `actor ${BALL}
{
  +NOINTERACTION
  states
  {
  Spawn:
    BAL1 A -1
    stop
  }
}
${[0, 1, 2].map((i) => `actor ZxHoldCrumb${i}
{
  +NOBLOCKMAP
  +NOGRAVITY
  states
  {
  Spawn:
    BAL1 A 20
    TNT1 A 0 A_SpawnItemEx("ZxHoldMark${i}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Stop
  }
}
actor ZxHoldMark${i}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  states
  {
  Spawn:
    BAL1 B -1
    Stop
  }
}`).join("\n")}
actor ZxHoldTarget 20790
{
  Health 100000
  Radius 16
  Height 56
  +SHOOTABLE +NOGRAVITY +DONTTHRUST +NOBLOOD
  states
  {
  Spawn:
    TNT1 A -1
    stop
  }
}
actor ZxHoldMorph : MorphedMonster
{
  Radius 20
  Height 56
  Monster
  states
  {
  Spawn:
    SPOS A 4
    SPOS B 4
    loop
  }
}
actor ZxHoldToken : Inventory
{
  Inventory.MaxAmount 1
}
actor ZxHoldItem : CustomInventory
{
  Radius 20
  Height 16
  states
  {
  Spawn:
    BON1 A -1
    stop
  Pickup:
    TNT1 A 0 A_GiveInventory("ZxHoldToken", 1)
    stop
  }
}
actor ZxHoldFreezer : PowerTimeFreezer
{
  Powerup.Duration 0x7FFFFFF
}
`;

// [Doruk-Aksoy] A cell's south-west corner, all of them within the 4096 units of the players' room that a server tells deaths ahead of their records in.
export const cornerOf = (k) => [576 + PITCH[0] * (k % PER_ROW), PITCH[1] * (Math.floor(k / PER_ROW) - 2)];

export function buildMap(starts = [[256, 256]]) {
  const m = new UdmfMap();
  const plain = () => ({ side: { texturemiddle: "STARTAN2" } });
  m.room(0, 0, 512, 512, ROOM, plain);
  starts.forEach(([x, y], i) => m.thing({ x, y, angle: 90, type: i + 1 }));
  for (const c of CELLS) {
    const [x, y] = cornerOf(c.k);
    m.room(x, y, x + SIZE[0], y + SIZE[1], ROOM, plain);
    if (!c.spawned) m.thing({ x: x + 192, y: y + 96, height: c.projectile ? 64 : c.name === "caco" ? 40 : 0, angle: 90, type: c.ed, id: c.tid });
    if (c.target) m.thing({ x: x + 192, y: y + c.target, height: c.targetZ || 0, angle: 270, type: 20790, id: c.tid + 100 });
    m.thing({ x: x + 40, y: y + 40, angle: 90, type: 20790, id: c.tid + 200 });
  }
  return m;
}

const fixture = () => fs.readFileSync(fileURLToPath(new URL("../fixtures/actorhold/holdt.o", import.meta.url)));
export function buildPk3(starts, extra = "") {
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(starts))) }, { name: "decorate.txt", data: DECORATE + extra },
    { name: "acs/holdt.o", data: fixture() }, { name: "LOADACS.txt", data: "holdt\n" }]);
}

// [Doruk-Aksoy] What the fixture said: its named numbers, its named faces, the tic it held on and the tics left each tic after.
export function readSaid(text) {
  const t = String(text), all = (re) => [...t.matchAll(re)];
  const said = {};
  for (const [, what, value] of all(/zxsaid (\w+) (-?\d+)/g)) (said[what] ||= []).push(Number(value));
  return {
    said,
    faces: Object.fromEntries(all(/zxface (\w+) (\S+) (\S+)/g).map((m) => [m[1], `${m[2]} ${m[3]}`])),
    held: Number(/zxheld (\d+)/.exec(t)?.[1] ?? NaN),
    left: all(/zxleft (\d+) (-?\d+) (-?\d+) (-?\d+)/g).map((m) => m.slice(1).map(Number)),
    saved: all(/zxsaved (-?\d+)/g).map((m) => Number(m[1])),
  };
}

export const FACES = { demon: "SARG H", demonsee: "SARG A", latepain: "SARG C", firepain: "SARG C", nopain: "#### #", nopainsee: "SARG A", painless: "#### #", keeps: "POSS H", nostate: "#### #", empty: "#### #", noactor: "#### #" };
export const ANSWERS = { long: 1, longleft: HOLD, rulerleft: 0, player: 0, activator: 0, playerleft: 0, corpse: 0, corpseleft: 0, noactor: 0, noactorleft: 0, negative: 0, free: 1,
  shorter: 1, killedleft: 0, morphleft: 0, state: 1, forever: -1, released: 1, releasedleft: 0, paintarget: 310 };

// [Doruk-Aksoy] What the fixture's answers have wrong.
export function saidFaults({ said, faces, held, left }) {
  const faults = [];
  for (const [what, want] of Object.entries(ANSWERS)) if (said[what]?.[0] !== want) faults.push(`${what} read ${said[what]?.[0]}, not ${want}`);
  if ((said.posed || []).join() !== "1,1,1,1,1,1") faults.push(`the holds with a pose returned ${said.posed}, not six 1s`);
  for (const [what, want] of Object.entries(FACES)) if (faces[what] !== want) faults.push(`the ${what} picture is ${faces[what]}, not ${want}`);
  if (left.length !== 80) faults.push(`${left.length} tics of holds were read, not 80`);
  for (const [tic, ...got] of left) {
    const t = tic - held;
    const want = [Math.max(HOLD - t, 0), t < 5 ? 30 - t : Math.max(15 - t, 0), t < 40 ? -1 : 0];
    // [Doruk-Aksoy] On the tics a script calls again, its answer depends on which of the two scripts ran first.
    const i = got.findIndex((v, n) => v !== want[n] && !(n === 1 && t === 5) && !(n === 2 && t === 40));
    if (i >= 0) { faults.push(`${t} tics in, the ${["long", "shorter", "forever"][i]} hold read ${got[i]} left, not ${want[i]}`); break; }
  }
  return faults;
}

// [Doruk-Aksoy] Each held shot and the one never held that flies beside it.
export const SHOTS = { bolt: "freebolt", boltever: "freebolt", dartever: "freedart", bouncer: "freebouncer" };
const looks = (r) => (r ? r.sprite : "nothing");
const spot = (r) => (r ? [r.x, r.y, r.z, r.angle].join() : "nothing");

// [Doruk-Aksoy] Judges an actor's rows by tic, 0 being the end of the tic that held it, from `at(name, t)` and the balls at each tic by cell; one line per fault, the first of each kind.
export function historyFaults(at, balls, last) {
  const faults = [];
  const say = (ok, text) => { if (!ok) faults.push(text); return ok; };
  const every = (from, to, bad) => { for (let t = from; t <= to; t++) { const text = bad(t); if (text) { faults.push(`${t} tics in, ${text}`); return; } } };
  // [Doruk-Aksoy] A clock's frame is the ruler's of as many tics before as it was held.
  for (const [name, n] of [["long", HOLD], ["shorter", 15], ["forever", 40], ["slider", HOLD], ["riser", HOLD], ["demon", null], ["nopain", HOLD], ["painless", HOLD], ["wound", HOLD]]) {
    if (n !== null) every(0, last, (t) => { const want = looks(at("ruler", Math.max(t - n, 0))); return looks(at(name, t)) !== want && `the ${name} actor shows ${looks(at(name, t))}, not ${want}`; });
  }
  for (const name of ["walker", "caco", "sleeper"]) every(1, HOLD, (t) => (spot(at(name, t)) !== spot(at(name, 0)) || looks(at(name, t)) !== looks(at(name, 0)))
    && `the ${name} went from ${spot(at(name, 0))} ${looks(at(name, 0))} to ${spot(at(name, t))} ${looks(at(name, t))} while held`);
  say(spot(at("walker", -1)) !== spot(at("walker", 0)), "the walker was not walking before it was held");
  say(spot(at("walker", HOLD + 1)) !== spot(at("walker", HOLD)), `the walker did not walk on tic ${HOLD + 1}`);
  say(at("caco", last)?.z > at("caco", 0)?.z + 8, "the cacodemon did not rise to its target after its hold, so its rest proves nothing");
  say(looks(at("sleeper", HOLD + 1)).startsWith("TROO"), `the sleeper shot while held shows ${looks(at("sleeper", HOLD + 1))} once released, not its See state`);

  const fired = (name, t) => balls(name, t);
  say(looks(at("shooter", 0)) === "TROOF", `the shooter was held on ${looks(at("shooter", 0))}, not its second attack frame`);
  every(0, HOLD, (t) => looks(at("shooter", t)) !== "TROOF" && `the shooter shows ${looks(at("shooter", t))}`);
  every(0, HOLD, (t) => looks(at("posed", t)) !== "POSSG" && `the shooter with a pose shows ${looks(at("posed", t))}, not its pain`);
  every(HOLD + 1, last, (t) => looks(at("posed", t)) !== looks(at("shooter", t)) && `the released shooter with a pose shows ${looks(at("posed", t))}, not ${looks(at("shooter", t))}`);
  for (const name of ["shooter", "posed"]) {
    say(fired(name, HOLD) === 0, `the ${name} fired ${fired(name, HOLD)} while held`);
    say(fired(name, last) === 1, `the ${name} had fired ${fired(name, last)} by the end, not 1`);
  }

  const faller = [0, 10, 40].map((t) => at("faller", t)?.z);
  say(faller[1] < faller[0] - 20 && faller[2] === 0, `the held faller was at ${faller.join(", ")}, not falling to the floor`);
  const slid = [0, 5, 60].map((t) => at("slider", t)?.x);
  say(slid[1] > slid[0] + 16 && slid[2] < slid[0] + 150 && at("slider", 60)?.vx === 0, `the held slider went ${slid.join(", ")}, not sliding to a stop`);
  say(at("riser", 6)?.z > 20 && at("riser", 60)?.z === 0, `the held riser was at ${at("riser", 6)?.z}, then ${at("riser", 60)?.z}, not up and down again`);

  say(at("pain", 10)?.health === 995, `the hit actor has ${at("pain", 10)?.health} health, not 995`);
  every(0, HOLD, (t) => looks(at("pain", t)) !== "POSSA" && `the hit actor shows ${looks(at("pain", t))} while held`);
  let hurt = false;
  for (let t = HOLD + 1; t <= last; t++) hurt ||= looks(at("pain", t)) === "POSSG";
  say(hurt, "the hit actor never showed pain after its hold either, so its rest proves nothing");
  say(at("wound", 10)?.health === 40, `the wounded actor has ${at("wound", 10)?.health} health, not 40`);

  every(6, 39, (t) => !/^TROO[I-L]$/.test(looks(at("killed", t))) && `the killed actor shows ${looks(at("killed", t))}, not its death`);
  say(spot(at("killed", 60)) !== spot(at("killed", 50)), "the raised actor did not walk at once");

  say(looks(at("demon", 1)) === "SARGH" && looks(at("demon", HOLD)) === "SARGH", `the held demon shows ${looks(at("demon", 1))} and ${looks(at("demon", HOLD))}, not SARGH`);
  say(looks(at("demon", HOLD + 1)) !== "SARGH", "the released demon still shows SARGH");
  every(0, HOLD, (t) => looks(at("latepain", t)) !== "SARGC" && `the pose past TNT1 and 0-tic frames shows ${looks(at("latepain", t))}, not SARGC`);
  every(0, HOLD, (t) => looks(at("keeps", t)) !== "POSSH" && `the pose of its own sprite shows ${looks(at("keeps", t))}, not POSSH`);
  for (const name of ["latepain", "keeps"]) every(HOLD + 1, last, (t) => { const want = looks(at("ruler", t - HOLD)); return looks(at(name, t)) !== want && `the released ${name} shows ${looks(at(name, t))}, not ${want}`; });
  every(0, 9, (t) => looks(at("state", t)) !== "POSSG" && `the actor with a pose shows ${looks(at("state", t))}, not POSSG`);
  every(10, HOLD, (t) => looks(at("state", t)) !== "TROOA" && `the actor sent to another state shows ${looks(at("state", t))}, not TROOA`);
  say(fired("state", 10) === 1 && fired("state", HOLD) === 1 && fired("state", last) === 2, `the actor sent to another state acted ${fired("state", 10)}, ${fired("state", HOLD)}, ${fired("state", last)} times, not 1, 1, 2`);
  every(10, HOLD, (t) => looks(at("reheld", t)) !== looks(at("ruler", 0)) && `the actor held again without a pose shows ${looks(at("reheld", t))}, not ${looks(at("ruler", 0))}`);

  say(at("soul", 0) && spot(at("soul", -2)) !== spot(at("soul", -1)), "the charging actor was not charging before it was held");
  every(1, HOLD, (t) => spot(at("soul", t)) !== spot(at("soul", 0)) && "the held charge went on");
  every(HOLD + 1, last, (t) => looks(at("soul", t)) !== "SKULA" && `the released charger shows ${looks(at("soul", t))}, not its See state`);
  every(1, HOLD, (t) => looks(at("dart", t)) !== looks(at("dart", 0)) && `the held fast projectile shows ${looks(at("dart", t))}, not ${looks(at("dart", 0))}`);
  say(looks(at("dart", HOLD + 2)) !== looks(at("dart", 0)) || looks(at("dart", HOLD + 1)) !== looks(at("dart", 0)), "the released fast projectile does not animate");
  // [Doruk-Aksoy] Each held shot hits its cell's wall or floor and plays its whole Death on the tics the shot never held does.
  const death = (name) => {
    const seen = Array.from({ length: last }, (_, i) => looks(at(name, i + 1)));
    return `Death from tic ${seen.indexOf("BAL1C") + 1} for ${["BAL1C", "BAL1D", "BAL1E"].map((look) => seen.filter((s) => s === look).length).join(", ")} tics, then ${seen.at(-1)}`;
  };
  for (const [name, free] of Object.entries(SHOTS)) {
    say(/ from tic ([1-9]|[1-4]\d) for [45], 5, 5 tics, then nothing$/.test(death(free)), `the ${free} never held showed its ${death(free)}, so the held ones prove nothing`);
    say(death(name) === death(free), `the ${name} held as it hit showed its ${death(name)}, not its ${death(free)}`);
  }
  every(0, HOLD, (t) => looks(at("half", t)) !== looks(at("half", 0)) && `the held actor of half tics shows ${looks(at("half", t))}, not ${looks(at("half", 0))}`);
  every(HOLD, last, (t) => looks(at("half", t)) !== looks(at("freehalf", t)) && `the released actor of half tics shows ${looks(at("half", t))}, not ${looks(at("freehalf", t))} as one never held`);
  let morphs = new Set();
  for (let t = 12; t <= 40; t++) morphs.add(looks(at("morph", t)));
  say(morphs.has("SPOSA") && morphs.has("SPOSB"), `the actor morphed while held shows ${[...morphs]}, not its new class moving`);
  return faults;
}

export const MOVES = { movekind: 2, movetic: 0, moveafter: 2, moveend: 0 };
export const TAKES = { itemheld: 1, itemtaken: 1, itemleft: 0 };
export const FREEZES = { frozenspent: 0, frozenend: 0 };
const named = (said, wants) => Object.entries(wants).flatMap(([k, v]) => (said[k]?.[0] === v ? [] : [`${k} read ${said[k]?.[0]}, not ${v}`]));

// [Doruk-Aksoy] Steps a tic at a time and keeps each tic's rows by level time.
export async function record(c, tics, { step = cap.stepTic, rows = actorRows } = {}) {
  const out = new Map();
  for (let i = 0; i < tics; i++) {
    await step(c);
    const list = await rows(c, { all: true });
    out.set(Number((await c.rpc("sim.tic", {})).leveltime), list);
  }
  return out;
}

// [Doruk-Aksoy] The recorded rows read as an actor's of a cell and as the balls standing in one, at a tic after `held`.
export function readHistory(history, held) {
  const rowsAt = (t) => history.get(held + 1 + t) || [];
  const at = (name, t) => rowsAt(t).find((r) => r.tid === cellOf(name).tid && r.c !== "ZxHoldTarget");
  const balls = (name, t) => {
    const [x, y] = cornerOf(cellOf(name).k);
    return rowsAt(t).filter((r) => r.c === BALL && r.x > x && r.x < x + SIZE[0] && r.y > y && r.y < y + SIZE[1]).length;
  };
  return { at, balls };
}

const AFTER = 70;
async function judgeHistory(c) {
  const heard = cap.listen(c);
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  await cap.exec(c, "puke 1", { quietMs: 60 });
  const history = await record(c, 25 + HOLD + AFTER + 8);
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  heard.off();
  const said = readSaid(heard.text());
  if (!Number.isFinite(said.held)) return ["the fixture never held its actors"];
  const { at, balls } = readHistory(history, said.held);
  return [...saidFaults(said), ...historyFaults(at, balls, HOLD + AFTER)];
}

async function judgeScript(c, script, tics, wants) {
  const heard = cap.listen(c);
  await cap.exec(c, `puke ${script}`, { quietMs: 60 });
  await cap.waitTics(c, tics);
  heard.off();
  return named(readSaid(heard.text()).said, wants);
}

// [Doruk-Aksoy] A hold with a pose saved halfway comes back with its tics, its pose, and its own picture after.
async function judgeSave(c) {
  const file = path.join(tempDir("actorhold"), "held.zds").replaceAll("\\", "/");
  const tid = cellOf("saved").tid, faults = [];
  const look = async () => looks((await actorRows(c, { all: true })).find((r) => r.tid === tid));
  const left = async () => readSaid(await cap.exec(c, "puke 6", { quietMs: 250 })).saved[0];
  const own = await look();
  await cap.exec(c, "puke 5", { quietMs: 60 });
  await cap.waitTics(c, 5);
  const before = await left();
  await cap.exec(c, `save "${file}"`, { quietMs: 400 });
  await cap.waitTics(c, 60);
  if (await left() !== 0) faults.push("the hold did not end before the save was loaded");
  await cap.exec(c, `load "${file}"`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  const shown = await look(), after = await left();
  if (!(before > 0 && after > 0 && after <= before)) faults.push(`a hold saved with ${before} tics left loaded with ${after}`);
  if (shown !== "POSSG") faults.push(`it loaded showing ${shown}, not its pose`);
  await cap.waitTics(c, 45);
  const end = await look();
  if (!/^POSS[A-D]$/.test(end) || !/^POSS[A-D]$/.test(own)) faults.push(`it shows ${end} after the hold, not a frame of its own`);
  return faults;
}

const PASSED = "held actors kept their frame, spot and angle for exactly their tics and went on where they were; they fell, slid, were hurt, killed, raised, morphed, exploded and picked up as ever, felt no pain, fired a held attack once, wore their poses, and kept their tics over a time freeze and a savegame";

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  const faults = await judgeHistory(c);
  faults.push(...await judgeScript(c, 3, 120, MOVES), ...await judgeScript(c, 4, 90, FREEZES), ...await judgeScript(c, 11, 60, TAKES), ...await judgeSave(c));
  return result(label, faults, PASSED);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "actorhold", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
