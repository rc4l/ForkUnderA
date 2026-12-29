// [Kaori-Chani] A player's missiles hit what their own screen showed: exit 0 when, at level 3 and
// on a slow, a jittered and a threaded shooter's link, each one that meets the target along the
// tics the shooter was behind hits them on the server, and each that passes them clear doesn't, at
// speeds of 20, 40, 50 and 60 and fast projectiles' 80, 100 and 180.
// [Kaori-Chani] The missile leaves the server's place for the shooter and on its j-th tic meets
// the others where the shooter's screen would have shown them j tics after the one the command
// told, so the lane flies each shot along the server's own record of the target from that tic.
// The target runs across a fixed line of fire, far enough off for every speed to have flight left
// after the tics it was behind, and a shot too near the edge of them is judged by neither rule.
// [Kaori-Chani] And one row for each speed, the target three tics' flight off, whose missile hits
// within those extra tics: every viewer, a late joiner too, still gets its spawn sound, the marks
// its states spawn and its trail, from the muzzle to the hit, with no gap, the sound only of those
// within earshot of the muzzle. Fast projectiles and a
// rocket fly a long row as well, whose trail goes on from those tics into the present. No viewer
// first sees a missile away from its muzzle, nor off the server's path once its slide is done, nor
// past where it hit.
// [Kaori-Chani] A missile the server destroys as it hits is judged the same: one with no Death, and
// one whose Death is a zero-tic state that spawns a marker the server leaves to each client. On a
// link that loses a datagram in twenty the rows are flown again, for that marker and for none drawn
// past its hit.
// [Kaori-Chani] And once with each hit's own frame lost, which one that flew on would show, and
// once with frames cut in two or more and only the datagrams that tell of the hit lost.
// [Kaori-Chani] And with a snapshot in twenty lost and nothing else, the strafing line's missiles
// fly on past any one lost refresh.
// [Kaori-Chani] And one that has passed the target as they step onto its line flies on, for every
// viewer, along the server's path.
//
// usage:  node scenarios/unlaggedmissile.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, AcsScript, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows, who } from "../src/netacs.mjs";
import { addClient, atLevel3, LEGACY_SERVER_CVARS, readEngineLog,
  SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { endsReport, serverReport } from "./netdeathloss.mjs";
import { silentWav } from "./netmusic.mjs";
import { machineFaults, threadedOf } from "./unlaggedhit.mjs";

// [Kaori-Chani] The speeds in units a tic, those from FAST up being fast projectiles.
export const SPEEDS = [20, 40, 50, 60, 80, 100, 180], FAST = 80;
export const MISSILE_RADIUS = 8, PLAYER_RADIUS = 16, HEIGHT = 56;
// [Kaori-Chani] The rows a pass shoots: how far off the target stands in tics of flight, NEAR ones
// within the extra tics and LONG ones past them.
export const NEAR = 3, LONG = 14;
export const ROWS = [...SPEEDS.map((speed) => ({ kind: "Near", speed, tics: NEAR })),
  ...[20, 80, 100, 180].map((speed) => ({ kind: "Long", speed, tics: LONG })),
  ...[40, 100].map((speed) => ({ kind: "Vanish", speed, tics: NEAR })),
  ...[40, 100].map((speed) => ({ kind: "Bare", speed, tics: NEAR })),
  ...[40, 180].map((speed) => ({ kind: "Cross", speed, tics: 16 })),
  { kind: "Gone", speed: 40, tics: LONG }];
// [Kaori-Chani] The kinds whose Death is one zero-tic state, a near row's and a long one's, and the
// kind with none.
export const ZERO_DEATHS = ["Vanish", "Gone"], NO_DEATH = "Bare";
// [Kaori-Chani] The kind whose target stands ASIDE of the line till so many tics after its shot has
// passed, far enough off for a viewer's second record, SECOND tics after its first, to be short.
export const CROSS = "Cross", CROSS_TICS = 14, ASIDE = 40, SECOND = 7;
export const PASSES = 2, ROW_GAP = 48, ROW_Y = 64, SHOOTER_X = 256;
// [Kaori-Chani] The tics a row waits, its players just put there, before and after its shot.
export const SETTLE = 30, AFTER = 15;
// [Kaori-Chani] Which a crossing target's is twice of, standing on the line for as long again.
export const afterOf = (kind) => (kind === CROSS ? 2 * AFTER : AFTER);
// [Kaori-Chani] The strafing line past the rows, the target's distance along it, its run of LEG
// tics each way at RUN units a tic, and the tics from shot to shot, which take every point of it.
export const LINE_Y = ROW_Y + (ROW_GAP * ROWS.length * PASSES) + 160, FAR = 1900;
export const RUN = 10, LEG = 13, SHOT_GAP = 7, CYCLES = 2 * LEG;
export const ROOM = [5600, LINE_Y + 160];
// [Kaori-Chani] A ceiling low enough for a target hung from it to be on the missiles' height.
export const CEILING = 88.5;
export const FIRST_TID = 41, SHOOTER = FIRST_TID, TARGET = FIRST_TID + 1;
// [Kaori-Chani] And the tics it has to fall up there before its run, which stops it falling.
export const HANG_TICS = 70;
export const STRAFE_SCRIPT = 2, HANG_SCRIPT = 3, ROW_SCRIPT = 100;
// [Kaori-Chani] The scripts that step a row's target onto its line, by row from the first.
export const STEP_SCRIPT = 200;
// [Kaori-Chani] And the one that sets actors circling by the rows' west wall, each with a record a
// tic, so with packets of at most PACKET bytes a tic's frame is cut in two or more.
export const SPIN_SCRIPT = 4, SPINNERS = 64, SPINNER = "ZxSpinner", PACKET = 600;
const STRINGS = ["DONTTHRUST", "REVERSEGRAVITY", SPINNER];

// [Kaori-Chani] Units inside or outside a meeting's edge that a shot isn't judged in, past the
// half tic of the target's run a whole number of tics rounds off.
export const MARGIN = 8;
// [Kaori-Chani] How far from the server's place on the tic told the shooter's frame may have had
// the target, on the median shot.
export const SHOWN_BAR = 2;
// [Kaori-Chani] The tics a drawn missile has to come from the muzzle to the server's path, and how
// far off it, in tics of flight and units, it may be drawn after.
export const SLIDE_TICS = 8, PATH_TICS = 0.5, PATH_SLACK = 8;
// [Kaori-Chani] Units a mark or a puff may stand past where its step leaves it.
export const TRAIL_SLACK = 6;
// [Kaori-Chani] The tics of flight between two puffs at most while a missile slides, a puff every
// fourth: 5.39 on an even clock, up to 6.05 where a client's tic ends a twentieth to a tenth of one
// early or late, as on any link, and 6.43 on the game thread, where one advance may be of two tics
// or none; a puff left out makes it eight or more.
export const SLIDE_PUFFS = 6.45;
// [Kaori-Chani] And from the last puff to the hit: a step behind, its own and three more, then less
// than one on the tic the Death comes, which leaves no smoke.
export const END_PUFFS = 6;
// [Kaori-Chani] Units past the server's place at its hit a mirror may be drawn: its last whole step
// ends within a radius of the contact a mirror stops at, and the wire rounds both.
export const PAST_SLACK = MISSILE_RADIUS + 1;
// [Kaori-Chani] How far off a sound at the default distances ends, S_CLIPPING_DIST, past which
// level 3 doesn't send it.
export const EARSHOT = 1200;
export const MARK = "ZxShotMark", TRAIL = "ZxShotTrail", SMOKE = "ZxShotSmoke", LASTS = 3500;
export const DEATH_MARK = "ZxShotDeath";

const stock = (speed) => (speed >= FAST ? "FastProjectile" : null);
export const shotName = (kind, speed) => `Zx${kind}${speed}`;
export const soundOf = (kind, speed) => `zx/${kind.toLowerCase()}${speed}`;
const lumpOf = (kind, speed) => `ZX${kind[0]}S${speed}`.toUpperCase();

const marks = (name) => ` A_SpawnItemEx("${name}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const deathOf = (kind) => (kind === NO_DEATH) ? "" : `  Death:\n${ZERO_DEATHS.includes(kind)
  ? `    TNT1 A 0${marks(DEATH_MARK)}` : "    MISL B 8 Bright"}\n    Stop\n`;

// [Kaori-Chani] A plain one for the strafing line, and a row's with its sound, the mark its spawn
// state makes a tic and the trail its engine does, a fast projectile's or a rocket's.
export function shotDecorate(kind, speed) {
  const fast = stock(speed), row = kind !== "Fly";
  const trail = !row ? "" : fast ? `  MissileType "${TRAIL}"\n` : "  +ROCKETTRAIL\n";
  const mark = row ? marks(MARK) : "";
  return `Actor ${shotName(kind, speed)}${fast ? ` : ${fast}` : ""}\n{\n  Projectile\n`
    + `  Radius ${MISSILE_RADIUS}\n  Height 8\n  Speed ${speed}\n  Damage 0\n${trail}`
    + `${row ? `  SeeSound "${soundOf(kind, speed)}"\n` : ""}  States\n  {\n  Spawn:\n`
    + `    MISL A 1 Bright${mark}\n    Loop\n${deathOf(kind)}  }\n}\n`;
}
const lasting = (name, replaces = "") => `Actor ${name}${replaces}\n{\n  +CLIENTSIDEONLY\n`
  + `  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A ${LASTS}\n    Stop\n  }\n}\n`;

// [Kaori-Chani] A weapon that fires straight along its owner's own aim: `fire` and `alt` states.
const weapon = (name, fire, alt = "") => `Actor ${name} : Weapon\n{\n  +WEAPON.NOAUTOAIM\n`
  + "  +WEAPON.AMMO_OPTIONAL\n  +WEAPON.NOALERT\n  States\n  {\n  Ready:\n"
  + "    TNT1 A 1 A_WeaponReady\n    Loop\n  Deselect:\n    TNT1 A 1 A_Lower\n    Loop\n"
  + `  Select:\n    TNT1 A 1 A_Raise\n    Loop\n  Fire:\n${fire}    Goto Ready\n`
  + `${alt && `  AltFire:\n${alt}    Goto Ready\n`}  }\n}\n`;
const shoots = (tics, name) => `    TNT1 A ${tics} A_FireCustomMissile("${name}", 0, 0)\n`;
export const FLIGHTS = "ZxFlights", ROWGUN = "ZxRowGun";
// [Kaori-Chani] A pass's states: each row's script puts both players on it, then its shot, with
// which a crossing target's step is timed, as lost commands put the shot off.
export const passStates = (pass) => ROWS.map((r, k) => `    TNT1 A ${SETTLE} ACS_ExecuteAlways(`
  + `${ROW_SCRIPT + (pass * ROWS.length) + k}, 0)\n` + ((r.kind !== CROSS) ? ""
    : `    TNT1 A 0 ACS_ExecuteAlways(${STEP_SCRIPT + (pass * ROWS.length) + k}, 0)\n`)
  + shoots(afterOf(r.kind), shotName(r.kind, r.speed)))
  .join("");

const SPIN = `Actor ${SPINNER}\n{\n  +NOGRAVITY\n  +NOBLOCKMAP\n  Radius 1\n  Height 1\n  States\n`
  + "  {\n  Spawn:\n    MISL A 0 A_SetAngle(angle + 40)\n"
  + "    MISL A 1 A_ChangeVelocity(2, 0, 0, CVF_RELATIVE | CVF_REPLACE)\n    Loop\n  }\n}\n";

export const DECORATE = [
  ...SPEEDS.map((s) => shotDecorate("Fly", s)), ...ROWS.map((r) => shotDecorate(r.kind, r.speed)),
  lasting(MARK), lasting(TRAIL), lasting(DEATH_MARK), lasting(SMOKE, " replaces RocketSmokeTrail"),
  weapon(FLIGHTS, `${SPEEDS.map((s) => shoots(SHOT_GAP, shotName("Fly", s))).join("")}`
    + "    TNT1 A 0 A_ReFire\n"),
  weapon(ROWGUN, passStates(0), passStates(1)), SPIN].join("\n");

const SOUND_SECONDS = 1;
// [Kaori-Chani] Each row's missile has a sound and a lump of its own, as sounds that share a lump
// are listed under one name.
export const SNDINFO = ["$pitchshiftrange 0", ...ROWS.flatMap((r) => [
  `${soundOf(r.kind, r.speed)} ${lumpOf(r.kind, r.speed)}`,
  `$limit ${soundOf(r.kind, r.speed)} 0`]), ""].join("\n");

const put = (tid, x, y, z = 0) => [tid, x * 65536, y * 65536, z * 65536, 0]
  .flatMap((v) => [PCD.PUSHNUMBER, v]).concat(PCD.SETACTORPOSITION, PCD.DROP);
// [Kaori-Chani] A leg of the target's run, SetActorVelocity(target, 0, north, 0, false, false)
// and a tic until it stands at the leg's end, as a tic may run none or two of its moves.
const runTo = (script, label, y, north) => script.label(label)
  .emit(...callFunc(ACSF.SetActorVelocity, [TARGET, 0, north * 65536, 0, 0, 0]), PCD.DROP,
    PCD.DELAYDIRECT, 1, PCD.PUSHNUMBER, TARGET, PCD.GETACTORY, PCD.PUSHNUMBER,
    (y - (north / 2)) * 65536, north > 0 ? PCD.GE : PCD.LE)
  .jump(PCD.IFNOTGOTO, label);
export const rowY = (row) => ROW_Y + (ROW_GAP * row);
export const rowOf = (row) => ({ ...ROWS[row % ROWS.length], row, y: rowY(row) });
export const SCRIPTS = [
  { number: 1, type: SCRIPT.ENTER, code: [PCD.PUSHNUMBER, 0, PCD.PLAYERNUMBER, PCD.PUSHNUMBER,
    FIRST_TID, PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID,
    ...callFunc(ACSF.SetActorFlag, [0, STRINGS.indexOf("DONTTHRUST"), 1]), PCD.DROP,
    PCD.TERMINATE] },
  { number: STRAFE_SCRIPT, type: SCRIPT.CLOSED, code: (start) => {
    const half = RUN * LEG / 2, script = new AcsScript().emit(...put(SHOOTER, SHOOTER_X, LINE_Y),
      ...put(TARGET, SHOOTER_X + FAR, LINE_Y - half), PCD.DELAYDIRECT, HANG_TICS);
    runTo(script, "north", LINE_Y + half, RUN);
    runTo(script, "south", LINE_Y - half, -RUN);
    return script.jump(PCD.GOTO, "north").emit(PCD.TERMINATE).words(start);
  } },
  { number: SPIN_SCRIPT, type: SCRIPT.CLOSED, code: [...Array.from({ length: SPINNERS }, (_, k) => [
    ...callFunc(ACSF.SpawnForced, [STRINGS.indexOf(SPINNER), (24 + (16 * (k % 3))) * 65536,
      (ROW_Y + (24 * k)) * 65536, 40 * 65536, 0, 0]), PCD.DROP]).flat(), PCD.TERMINATE] },
  { number: HANG_SCRIPT, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActorFlag,
    [TARGET, STRINGS.indexOf("REVERSEGRAVITY"), 1]), PCD.DROP, PCD.TERMINATE] },
  ...Array.from({ length: ROWS.length * PASSES }, (_, k) => {
    const { kind, speed, tics, y } = rowOf(k), x = SHOOTER_X + (speed * tics);
    return { number: ROW_SCRIPT + k, type: SCRIPT.CLOSED, code: [...put(SHOOTER, SHOOTER_X, y),
      ...put(TARGET, x, (kind === CROSS) ? y + ASIDE : y), PCD.TERMINATE] };
  }),
  ...Array.from({ length: ROWS.length * PASSES }, (_, k) => rowOf(k))
    .filter((r) => r.kind === CROSS).map(({ speed, tics, row, y }) => ({
      number: STEP_SCRIPT + row, type: SCRIPT.CLOSED, code: [PCD.DELAYDIRECT, CROSS_TICS,
        ...put(TARGET, SHOOTER_X + (speed * tics), y), PCD.TERMINATE] }))];

// [Kaori-Chani] One room: the two players' starts on the strafing line, the viewers' behind the
// rows' west end, within earshot of every shot and out of every line of fire.
export function buildMissileMap() {
  const m = new UdmfMap();
  m.room(0, 0, ...ROOM, { heightfloor: 0, heightceiling: Math.floor(CEILING), ceilingplane_a: 0,
    ceilingplane_b: 0, ceilingplane_c: -1, ceilingplane_d: CEILING, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 },
  () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: SHOOTER_X, y: LINE_Y, angle: 0, type: 1 });
  m.thing({ x: SHOOTER_X + FAR, y: LINE_Y, angle: 180, type: 2 });
  m.thing({ x: 64, y: 650, angle: 0, type: 3 });
  m.thing({ x: 64, y: 850, angle: 0, type: 4 });
  return m;
}

export function buildMissilePk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMissileMap(),
      { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "sndinfo.txt", data: SNDINFO },
    ...ROWS.map((r) => ({ name: `sounds/${lumpOf(r.kind, r.speed)}.wav`,
      data: silentWav(SOUND_SECONDS) }))]);
}

const median = (xs) => {
  const s = [...xs].sort((a, b) => a - b);
  return s.length ? s[Math.floor(s.length / 2)] : NaN;
};
export const speedOf = (shot) => Math.round(Math.hypot(...shot.vel));

// [Kaori-Chani] A player's place on any tic, by a server's report of its tics, or null outside it.
export function placesOf(report, player) {
  const at = new Map((report?.tics ?? []).map(([tic, players]) => [tic, players[player]]));
  return (tic) => {
    const low = Math.floor(tic), a = at.get(low), b = at.get(Math.ceil(tic));
    return (a && b) ? a.map((v, i) => v + ((b[i] - v) * (tic - low))) : null;
  };
}

// [Kaori-Chani] What a shot east does to a target whose place `after` tic `from` it meets tic by
// tic: "hit" or "miss" clear by the margin, "close" between, null where the record ends.
export function meeting(shot, placeAt, from) {
  const reach = shot.radius + PLAYER_RADIUS, v = shot.vel[0];
  let result = "miss";
  for (let j = 1; ; j++) {
    const at = placeAt(from + j);
    if (!at || !(v > 0)) return null;
    const x0 = shot.start[0] + ((j - 1) * v), x1 = x0 + v, off = Math.abs(at[1] - shot.start[1]);
    const over = (r) => (x1 > at[0] - r) && (x0 < at[0] + r) && (off < r);
    if (over(reach - MARGIN)) return "hit";
    if (over(reach + MARGIN)) result = "close";
    if (x0 > at[0] + reach + MARGIN) return result;
  }
}

// [Kaori-Chani] The strafing line's faults and figures by speed: a clear hit on the shooter's
// screen that wasn't one on the server, or the other way about. Void where a speed had no clear hit
// or miss, or no hit that a server which left the target in the present would have missed.
export function strafeFaults(shots, placeAt, target) {
  const faults = [], figures = [];
  for (const speed of SPEEDS) {
    const n = { hit: 0, lost: 0, miss: 0, stray: 0, close: 0, told: 0 };
    for (const s of shots.filter((x) => speedOf(x) === speed)) {
      const want = meeting(s, placeAt, s.drawn[target]), got = s.hit === target;
      if ((want === null) || (want === "close")) { n.close++; continue; }
      n[want]++;
      if (want === "hit") n.told += (meeting(s, placeAt, s.tic) === "miss") ? 1 : 0;
      if ((want === "hit") && !got) n.lost++;
      if ((want === "miss") && got) n.stray++;
    }
    if (n.lost) {
      faults.push(`${n.lost} of ${n.hit} missiles of speed ${speed} missed a target the shooter's `
        + "screen had them hit");
    }
    if (n.stray) {
      faults.push(`${n.stray} of ${n.miss} of speed ${speed} hit one it had them miss`);
    }
    if (!n.hit || !n.miss || !n.told) {
      faults.push(`speed ${speed} tested nothing: ${n.hit} clear hits, ${n.told} of which the `
        + `present would miss, and ${n.miss} clear misses`);
    }
    figures.push(`${speed}: ${n.hit - n.lost}/${n.hit} hits, ${n.miss - n.stray}/${n.miss} misses, `
      + `${n.close} close`);
  }
  return { faults, figures: figures.join("; ") };
}

// [Kaori-Chani] Whether the tic each command told of the target is the one its frame showed them
// on: the median distance between the server's place on it and the frame's, of the shots found.
export function shownFaults(shots, commands, placeAt, target) {
  const byTic = new Map((commands?.commands ?? []).map(([tic, , shown]) => [tic, shown[target]]));
  const apart = shots.flatMap((s) => {
    const shown = byTic.get(s.command), at = placeAt(s.drawn[target]);
    return (shown && at) ? [Math.hypot(...shown.map((v, i) => v - at[i]))] : [];
  });
  const back = median(shots.map((s) => s.tic - s.drawn[target]));
  const figures = `the target drawn ${back.toFixed(2)} tics behind, ${median(apart).toFixed(2)} `
    + `units from the server's place then on the median of ${apart.length} shots`;
  const faults = (apart.length < shots.length / 2)
    ? [`only ${apart.length} of ${shots.length} shots' commands were kept by the shooter`]
    : !(median(apart) <= SHOWN_BAR) ? [`the tic told isn't what the shooter's frame showed: `
      + figures] : [];
  return { faults, figures };
}

// [Kaori-Chani] The tics before a shot's own its mirror may be drawn on, as a jittered client's
// clock runs ahead of its records.
export const EARLY = 3;
// [Kaori-Chani] The mirror a client drew of a server's missile: the first of its id and name drawn
// on a tic from the shot's on.
export const mirrorOf = (shot, drawn) => (drawn ?? []).filter((d) => (d.id === shot.id)
  && (d.name === shot.name) && ((d.places[0] ?? d.dead)?.[0] >= shot.tic - EARLY))
  .sort((a, b) => (a.places[0] ?? a.dead)[0] - (b.places[0] ?? b.dead)[0])[0] ?? null;

// [Kaori-Chani] Where the server's missile was along its flight as a tic began, a fraction between
// its places a tic apart, from its first after the shot's own tic; null for one that ended in it.
export function pathOf(shot) {
  const first = shot.places[0];
  return first ? (tic) => first[1] + ((tic - first[0]) * shot.vel[0]) : null;
}

// [Kaori-Chani] Whether a place a client drew behind the server's path is a missile waiting at the
// target: within reach of them, on a tic that one passed their body by under the margin. A late tic
// may still tell of a hit, so a mirror waits at one it expects, and goes on once told of a miss.
export function waitsAt([tic, x], pathX, shot, placeAt) {
  const reach = shot.radius + PLAYER_RADIUS, t = Math.floor(tic);
  return (x < pathX) && [t - 1, t, t + 1].some((n) => {
    const at = placeAt(n);
    return at && (Math.abs(x - at[0]) <= reach + 1)
      && (Math.abs(at[1] - shot.start[1]) < reach + MARGIN);
  });
}
// [Kaori-Chani] The most of a mirror's tics in a row it may wait so.
export const WAIT_TICS = 2;

// [Kaori-Chani] One viewer's mirrors against the server's shots: each drawn, first from its muzzle,
// and on the server's path from SLIDE_TICS on till two tics short of its end, one that missed on
// past the target, on the target's own client too, which draws its player ahead of the server.
// [Kaori-Chani] With `placeAt`, the target's place on a tic, those only waiting at them are told.
export function drawnFaults(shots, drawn, placeAt = null) {
  let missing = 0, partway = 0, worst = 0, off = 0, most = 0, alive = 0, waited = 0;
  for (const s of shots) {
    const d = mirrorOf(s, drawn);
    if (!d) { missing++; continue; }
    const v = s.vel[0], from = (d.from[0] - s.start[0]) / v, path = pathOf(s);
    if (d.alive) alive++;
    // [Kaori-Chani] One that had hit by its first frame covers its whole way in that tic.
    const far = d.places.length ? Math.abs(from) : 0;
    if (far * v > v + PATH_SLACK) partway++;
    worst = Math.max(worst, far);
    const astray = !path ? [] : d.places.slice(SLIDE_TICS)
      .filter((p) => path(p[0]) <= (s.end ? s.end[1] : Infinity) - (2 * v))
      .map((p) => ({ p, by: Math.abs(p[1] - path(p[0])) }));
    most = Math.max(most, ...astray.map((a) => a.by / v));
    const strays = astray.filter((a) => a.by > (PATH_TICS * v) + PATH_SLACK);
    if (!strays.length) continue;
    if (placeAt && (strays.length <= WAIT_TICS)
      && strays.every(({ p }) => waitsAt(p, path(p[0]), s, placeAt))) waited++;
    else off++;
  }
  const faults = [];
  if (missing) faults.push(`it never drew ${missing} of ${shots.length} missiles`);
  if (partway) {
    faults.push(`it first drew ${partway} of ${shots.length} away from the muzzle, `
      + `${worst.toFixed(1)} tics of flight at most`);
  }
  if (off) {
    faults.push(`it drew ${off} of ${shots.length} off the server's path, by ${most.toFixed(1)} `
      + "tics of flight at most");
  }
  return { off, waited, faults, figures: `drew ${alive} of ${shots.length} in flight, first within `
    + `${worst.toFixed(2)} tics of the muzzle, then within ${most.toFixed(2)} of the path`
    + (waited ? `, ${waited} of them waiting at the target they missed` : "") };
}

// [Kaori-Chani] The share of a viewer's flights that may leave the server's path where snapshots
// are lost: a refresh lost stops none, but it and its resending do, about one of 189.
export const LOST_SHARE = 0.03;
export function lostFaults(off, shots) {
  const most = Math.floor(LOST_SHARE * shots);
  return (off <= most) ? [] : [`with snapshots lost it drew ${off} of ${shots} off the server's `
    + `path, more than the ${most} two lost in a row may stop`];
}
// [Kaori-Chani] And those a late tic may leave waiting at the target, under the same share.
export function waitFaults(waited, shots) {
  const most = Math.floor(LOST_SHARE * shots);
  return (waited <= most) ? [] : [`it had ${waited} of ${shots} wait at a target they missed, `
    + `more than the ${most} late tics may leave there`];
}

// [Kaori-Chani] A viewer's missiles that got a second mirror: another of a shot's id and name,
// before the next shot of both.
export function twiceFaults(shots, drawn) {
  const begun = (d) => (d.places[0] ?? d.dead)[0];
  const twice = shots.filter((s) => {
    const next = Math.min(Infinity, ...shots.filter((o) => (o.id === s.id) && (o.name === s.name)
      && (o.tic > s.tic)).map((o) => o.tic));
    return (drawn ?? []).filter((d) => (d.id === s.id) && (d.name === s.name)
      && (begun(d) >= s.tic - EARLY) && (begun(d) < next - EARLY)).length > 1;
  });
  return twice.length ? [`it drew ${twice.length} of ${shots.length} with a second mirror`] : [];
}

// [Kaori-Chani] One viewer's missiles drawn past their hit, by any frame or at a tic's end, on a
// target that stands still, whom a client has where the server does, so nothing excuses it.
export function pastFaults(shots, drawn) {
  const past = shots.filter((s) => s.end).map((s) => {
    const d = mirrorOf(s, drawn);
    return d ? Math.max(...[d.furthest, ...d.places].map((p) => p[1] - s.end[1])) : 0;
  }).filter((far) => far > PAST_SLACK);
  return past.length ? [`it drew ${past.length} of ${shots.length} past their hit, by `
    + `${Math.max(...past).toFixed(0)} units at most`] : [];
}

// [Kaori-Chani] What a line of `xs` leaves open between a muzzle and a hit, its places `step`
// apart: its start, its end past `last` or one past `gap` between; null when it covers the way.
export function openIn(xs, { from, to, step, slack = TRAIL_SLACK, gap: least = step,
  last = step + slack }) {
  const s = [...xs].sort((a, b) => a - b), most = step + slack;
  if (!s.length) return "there is none";
  if (s[0] > from + most) return `it starts ${(s[0] - from).toFixed(0)} units from the muzzle`;
  if (s.at(-1) < to - last) return `it ends ${(to - s.at(-1)).toFixed(0)} units short of the hit`;
  const gap = Math.max(0, ...s.slice(1).map((x, i) => x - s[i]));
  return (gap > least + slack) ? `it has a gap of ${gap.toFixed(0)} units` : null;
}

// [Kaori-Chani] One viewer's row: the marks its spawn state makes, one a tic from its first, its
// trail, eight a tic or a puff every fourth, its spawn sound, and a zero-tic Death's marker, once
// and within a tic's flight of the hit. `rows` are the viewer's actors, `away` how far it stood
// from the muzzle.
export function rowFaults(shot, { kind, speed, y }, rows, heard, away = 0) {
  const on = (cls) => rows.filter((r) => (r.c === cls) && (Math.abs(r.y - y) < ROW_GAP / 2))
    .map((r) => r.x);
  const way = { from: shot.start[0], to: shot.end[1] }, long = way.to - way.from;
  // [Kaori-Chani] A mark a tic, two tics' flight apart at most while the missile slides.
  const lines = [["marks", MARK, speed, TRAIL_SLACK, 2 * speed]];
  if (speed >= FAST) lines.push(["trail", TRAIL, speed / 8, TRAIL_SLACK]);
  else {
    lines.push(["smoke", SMOKE, speed * 4, speed + TRAIL_SLACK, (SLIDE_PUFFS - 1) * speed,
      END_PUFFS * speed]);
  }
  const name = `the ${kind.toLowerCase()} row of speed ${speed}`;
  const faults = lines.filter(([, , step]) => long > step).flatMap(([what, cls, step, slack,
    gap, last]) => {
    const open = openIn(on(cls), { ...way, step, slack, gap, last });
    return open ? [`${name}'s ${what}: ${open}`] : [];
  });
  if ((away < EARSHOT) && !heard.has(soundOf(kind, speed))) {
    faults.push(`${name} made no spawn sound`);
  }
  return [...faults, ...deathFaults(shot, { kind, speed, y }, rows)];
}

// [Kaori-Chani] A viewer's row's Death: a zero-tic one's marker once, by the hit; none else's.
export function deathFaults(shot, { kind, speed, y }, rows) {
  if (!ZERO_DEATHS.includes(kind)) return [];
  const name = `the ${kind.toLowerCase()} row of speed ${speed}`;
  const at = rows.filter((r) => (r.c === DEATH_MARK) && (Math.abs(r.y - y) < ROW_GAP / 2))
    .map((r) => Math.abs(r.x - shot.end[1]));
  if (at.length !== 1) return [`${name}'s Death left ${at.length} markers, not 1`];
  return (at[0] > speed + TRAIL_SLACK)
    ? [`${name}'s Death left its marker ${at[0].toFixed(0)} units from the hit`] : [];
}

// [Kaori-Chani] What a pass is judged by, and what it only tells of: all of it judged, but on a
// link that loses datagrams `always` alone, the zero-tic Deaths' hits and markers and what is
// drawn past a hit.
export function splitFaults(all, always, lossy) {
  return lossy ? { faults: always, told: all.filter((f) => !always.includes(f)) }
    : { faults: all, told: [] };
}

// [Kaori-Chani] The server's part of a row: its shot hit the target, a near one's within the tic it
// was fired in, which is within its extra tics, and a long one's after; one it had passed, none.
export function rowHitFaults(shot, { kind, speed, tics }, target) {
  const name = `the ${kind.toLowerCase()} row of speed ${speed}`;
  if (!shot) return [`${name} was never shot`];
  if (kind === CROSS) {
    return (shot.hit === target) ? [`${name} hit the target it should have passed by then`] : [];
  }
  if ((shot.hit !== target) || !shot.end) return [`${name}'s missile didn't hit the target`];
  const within = shot.end[0] === shot.tic;
  if ((tics === NEAR) && !within) {
    return [`${name}'s hit came ${shot.end[0] - shot.tic} tics after its shot's, not in its extra `
      + "tics"];
  }
  if ((tics === LONG) && within) return [`${name}'s hit came in its extra tics`];
  return [];
}

// [Kaori-Chani] The spawn sounds a listsoundchannels names.
export const soundsIn = (text) => ROWS.map((r) => soundOf(r.kind, r.speed))
  .filter((n) => String(text).split(/\r?\n/).some((l) => l.startsWith(`${n} at (`)));

// [Kaori-Chani] The datagrams a frame was cut in over a server's last report, null without its
// line, and the least that show the rows' frames were cut.
export const cutOf = (text) => {
  const all = [...String(text).matchAll(/\[snap\] chunking: ([\d.]+) chunks\/frame/g)];
  return all.length ? Number(all.at(-1)[1]) : null;
};
export const CUT = 1.9;

const read = async (c, what) =>
  parseConsoleJson(await cap.exec(c, `fua_missile_report ${what}`, cap.SLOW_COMMAND));
const reset = async (set) => {
  for (const m of [set.server, ...set.clients]) {
    await cap.exec(m.c, "fua_missile_report reset", { quietMs: 100 });
  }
};
// [Kaori-Chani] Whether a printinv lists an item.
export const listsItem = (text, name) => String(text).split(/\r?\n/)
  .some((l) => l.trim().startsWith(`${name} #`));
// [Kaori-Chani] Switches to a gun once its client has it, as a use of one still on its way does
// nothing: false if it never came.
const armWith = async (sc, c, name) => {
  for (let tries = 0; tries < 30; tries++) {
    if (listsItem(await cap.exec(c, "printinv", { quietMs: 100 }), name)) {
      await cap.exec(c, `use ${name}`, { quietMs: 60 });
      await cap.waitTics(sc, 60);
      return true;
    }
    await cap.waitTics(sc, 10);
  }
  return false;
};

// [Kaori-Chani] A pass over the rows, its button tapped, each viewer's sounds listed throughout.
async function shootRows(sc, shooter, button, viewers) {
  const heard = viewers.map(() => new Set());
  await cap.exec(shooter.c, `+${button}`, { quietMs: 40 });
  await cap.waitTics(sc, 3);
  await cap.exec(shooter.c, `-${button}`, { quietMs: 40 });
  const ticOf = async () => cap.ticOf(await sc.rpc("sim.tic"));
  const until = await ticOf() + ROWS.reduce((n, r) => n + SETTLE + afterOf(r.kind), 70);
  while (await ticOf() < until) {
    await Promise.all(viewers.map(async (m, k) => {
      const text = await cap.exec(m.c, "listsoundchannels", { quietMs: 60 });
      soundsIn(text).forEach((n) => heard[k].add(n));
    }));
  }
  return heard;
}

// [Kaori-Chani] Both passes, the second with a client that joined after the first, and each
// viewer's faults over the rows it was there for.
async function judgeRows(set, shooter, target, config) {
  const sc = set.server.c, faults = [], always = [], figures = [];
  await reset(set);
  if (config.split) {
    await cap.exec(sc, `puke ${SPIN_SCRIPT}`, { quietMs: 100 });
    await cap.waitTics(sc, 35);
  }
  if (config.deathloss) {
    await cap.exec(sc, `fua_snap_debug_deathloss ${config.deathloss}`, { quietMs: 100 });
  }
  if (config.lossy) {
    await serverReport(set);
    await cap.exec(sc, "fua_snap_stats 600", { quietMs: 100 });
  }
  const seen = new Map(set.clients.map((m) => [m, 0]));
  const heard = [await shootRows(sc, shooter, "attack", set.clients)];
  if (config.lateJoin) {
    const late = await addClient(set, { role: "latejoin", lag: Number(config.lag ?? 0) });
    seen.set(late, 1);
    await cap.exec(late.c, "fua_missile_report reset", { quietMs: 100 });
    await cap.waitTics(sc, 35);
  }
  heard.push(await shootRows(sc, shooter, "altattack", set.clients));
  const report = await read(sc, "shots"), level3 = atLevel3(config);
  const shotOf = (row) => report.shots.find((s) => (s.name !== undefined)
    && (s.name === shotName(rowOf(row).kind, rowOf(row).speed))
    && (Math.abs(s.start[1] - rowY(row)) < ROW_GAP / 2));
  const rows = Array.from({ length: ROWS.length * PASSES }, (_, k) => rowOf(k));
  const hits = rows.map((r) => rowHitFaults(shotOf(r.row), r, target.player));
  faults.push(...hits.flat().map((f) => `the server: ${f}`));
  always.push(...hits.filter((_, k) => ZERO_DEATHS.includes(rows[k].kind)).flat()
    .map((f) => `the server: ${f}`));
  figures.push(`${hits.filter((h) => !h.length).length} of ${rows.length} rows hit as they should`);
  for (const [m, from] of seen) {
    const actors = await actorRows(m.c, { all: true });
    const mine = rows.filter((r) => (r.row >= from * ROWS.length) && shotOf(r.row)?.end);
    const open = mine.filter((r) => r.kind !== CROSS)
      .flatMap((r) => rowFaults(shotOf(r.row), r, actors,
      heard[Math.floor(r.row / ROWS.length)][set.clients.indexOf(m)],
      (m === target) ? r.speed * r.tics : 0));
    const shots = mine.map((r) => shotOf(r.row));
    const seenBy = level3 ? (await read(m.c, "drawn")).drawn : [];
    const drawn = level3 ? drawnFaults(shots, seenBy) : { faults: [], figures: "" };
    const seldom = [...pastFaults(shots, seenBy), ...twiceFaults(shots, seenBy)];
    faults.push(...[...open, ...drawn.faults, ...seldom].map((f) => `${who(m)}: ${f}`));
    always.push(...[...mine.flatMap((r) => deathFaults(shotOf(r.row), r, actors)), ...seldom]
      .map((f) => `${who(m)}: ${f}`));
    figures.push(`${who(m)} ${drawn.figures || `had ${open.length} rows' parts missing`}`);
  }
  if (report.cut !== 0) faults.push(`${report.cut} commands were cut short on the rows`);
  if (config.lossy) {
    const { dropped, text } = await endsReport(set);
    figures.push(text);
    if (config.split) {
      await cap.waitTics(sc, 35);
      const cut = cutOf(readEngineLog(set.server.inst));
      figures.push(`${cut} datagrams a frame`);
      if (!(cut >= CUT)) always.push(`the server cut a frame in ${cut} datagrams, not ${CUT}`);
    }
    await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
    // [Kaori-Chani] A long row's hit is an event of its own, one each at the least.
    const least = config.deathloss ? rows.filter((r) => r.kind === "Long").length : 0;
    if (config.deathloss) figures.push(`${dropped} datagrams dropped`);
    if (!(dropped >= least)) always.push(`the cvar dropped ${dropped} datagrams, not ${least}`);
  }
  const split = splitFaults(faults, always, config.lossy);
  return { faults: split.faults, figures: [...figures, ...split.told.map((f) => `told ${f}`)] };
}

// [Kaori-Chani] Whether the strafing line fails only for speeds it had nothing to judge at, which
// another round of shots can put right and a wrong hit or miss can't be put right by.
export const strafeVoid = (faults) => (faults.length > 0)
  && faults.every((f) => f.includes(" tested nothing: "));

// [Kaori-Chani] A round of the strafing line, the seven shots over and over: the shots, the
// target's places, and the faults and figures of what each client drew.
async function strafeRound(set, shooter, target, config) {
  const sc = set.server.c, faults = [], figures = [], lost = [];
  await reset(set);
  if (config.snaploss) {
    await cap.exec(sc, `fua_snap_debug_loss ${config.snaploss}`, { quietMs: 100 });
  }
  await cap.exec(shooter.c, "+attack", { quietMs: 40 });
  await cap.waitTics(sc, CYCLES * SPEEDS.length * SHOT_GAP, { timeoutMs: 90000 });
  await cap.exec(shooter.c, "-attack", { quietMs: 40 });
  await cap.waitTics(sc, (FAR / Math.min(...SPEEDS)) + 60);
  if (config.snaploss) await cap.exec(sc, "fua_snap_debug_loss 0", { quietMs: 100 });
  const report = await read(sc, "shots");
  const placeAt = placesOf(await read(sc, `tics ${target.player}`), target.player);
  const shots = report.shots.filter((s) => s.drawn[target.player] !== undefined);
  if (report.cut !== 0) faults.push(`${report.cut} commands were cut short as the target ran`);
  if (atLevel3(config)) {
    const told = shownFaults(shots, await read(shooter.c, "commands"), placeAt, target.player);
    faults.push(...told.faults);
    figures.push(told.figures);
    for (const m of set.clients) {
      const seenBy = (await read(m.c, "drawn")).drawn;
      const drawn = drawnFaults(shots, seenBy, config.jitter ? placeAt : null);
      faults.push(...[...drawn.faults, ...twiceFaults(shots, seenBy),
        ...waitFaults(drawn.waited, shots.length)]
        .map((f) => `${who(m)}: ${f}`));
      figures.push(`${who(m)} ${drawn.figures}`);
      lost.push(...lostFaults(drawn.off, shots.length).map((f) => `${who(m)}: ${f}`));
    }
  }
  if (shots.length < CYCLES * SPEEDS.length / 2) lost.push(`only ${shots.length} shots flew`);
  return { shots, placeAt, faults, figures, lost };
}

// [Kaori-Chani] The strafing line, the target set running, with a second round where the first had
// nothing to judge at a speed, as each has but a few clear hits; both rounds' shots count.
async function judgeStrafe(set, shooter, target, config) {
  const sc = set.server.c;
  await cap.exec(sc, `puke ${STRAFE_SCRIPT}`, { quietMs: 100 });
  await cap.waitTics(sc, HANG_TICS + 35);
  const rounds = [await strafeRound(set, shooter, target, config)];
  const judged = () => strafeFaults(rounds.flatMap((r) => r.shots), (tic) => rounds
    .reduce((at, r) => at ?? r.placeAt(tic), null), target.player);
  let hits = judged();
  if (!config.snaploss && strafeVoid(hits.faults)) {
    rounds.push(await strafeRound(set, shooter, target, config));
    hits = judged();
  }
  const faults = [...hits.faults, ...rounds.flatMap((r) => r.faults)];
  const figures = [...(rounds.length > 1 ? ["two rounds of shots"] : []), hits.figures,
    ...rounds.flatMap((r) => r.figures)];
  if (config.snaploss) {
    return { faults: rounds[0].lost, figures: [...figures, ...faults.map((f) => `told ${f}`)] };
  }
  return { faults, figures };
}

export function verdict(label, { faults, figures }, reported) {
  const told = figures.filter(Boolean).join("; ");
  if (reported) {
    return { line: `PASS ${label}, reported only${faults.length ? ` (${faults.join("; ")})` : ""}: `
      + told, failed: 0 };
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${told})`, failed: 1 }
    : { line: `PASS ${label}: ${told}`, failed: 0 };
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const [shooter, target] = set.clients;
  const threadedWas = await threadedOf(shooter.c);
  if (config.threaded) await cap.exec(shooter.c, "fua_client_gamethread 1", { quietMs: 100 });
  for (const name of [ROWGUN, FLIGHTS]) await cap.exec(shooter.c, `give ${name}`, { quietMs: 60 });
  const parts = [], arm = async (name) => {
    if (!await armWith(sc, shooter.c, name)) {
      parts.push({ faults: [`the shooter never got its ${name}`], figures: [] });
    }
  };
  if (config.rows) {
    await arm(ROWGUN);
    parts.push(await judgeRows(set, shooter, target, config));
  }
  if (config.hung) await cap.exec(sc, `puke ${HANG_SCRIPT}`, { quietMs: 100 });
  if (!config.lossy) {
    await arm(FLIGHTS);
    parts.push(await judgeStrafe(set, shooter, target, config));
  }
  const threadedNow = await threadedOf(shooter.c);
  const ran = (threadedNow === null) ? null : threadedNow - (threadedWas ?? 0);
  if (config.threaded) await cap.exec(shooter.c, "fua_client_gamethread 0", { quietMs: 100 });
  return verdict(label, { faults: [...parts.flatMap((p) => p.faults),
    ...machineFaults({ threaded: config.threaded }, ran, 0)],
  figures: parts.flatMap((p) => p.figures) }, config.reported);
}

const seats = { players: 2, observers: 1 };
const PING = { lag: "100" }, JITTER_MS = 60, LOSS_PERCENT = "5";
const JITTER = { jitter: `${JITTER_MS},${JITTER_MS},0` };
const legacy = LEGACY_SERVER_CVARS;
// [Kaori-Chani] sv_unlaggedmissiles is left at its default, which these judge too.
export const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacyping100", ...seats, ...PING, rows: true, serverCvars: legacy, reported: true },
  { name: "snap3ping100", ...seats, ...PING, rows: true, lateJoin: true, serverCvars: level3 },
  { name: "snap3ping100threaded", ...seats, ...PING, rows: true, threaded: true,
    serverCvars: level3 },
  { name: "snap3ping100loss", ...seats, ...PING, loss: LOSS_PERCENT, rows: true, lossy: true,
    serverCvars: level3 },
  { name: "snap3ping100deathloss", ...seats, ...PING, rows: true, lossy: true, deathloss: 1,
    serverCvars: level3 },
  { name: "snap3ping100splitloss", ...seats, ...PING, rows: true, lossy: true, deathloss: 2,
    split: true, serverCvars: { ...level3, sv_maxpacketsize: PACKET } },
  { name: "snap3ping100snaploss", ...seats, ...PING, snaploss: 5, serverCvars: level3 },
  { name: "snap3jitter", ...seats, ...PING, ...JITTER, serverCvars: level3 },
  { name: "snap3hung", ...seats, ...PING, hung: true, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "unlaggedmissile", wad: buildMissilePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
