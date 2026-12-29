// [Doruk-Aksoy] The sub-tic ready window (features/subtic): exit 0 when, stepped a tic at a time, a weapon whose ready frame is passed through in
// one tic still fires on that tic, even when a jump right after it clears the ready flags, by its fraction or by its Ready speed, and a weapon
// whose passed-through ready frame is followed by a 9.5-tic busy frame fires only when its ready frame comes round, never during the busy frame.
// A build without the window never fires the first two and fires the third at once.
//
// usage:  node scenarios/subticready.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const WEAPON = 1, RAISED = 33, FIRE_FRAME = 2, BUSY_FRAME = 1, FIRE_TICS = 4;
// [Doruk-Aksoy] The raise's limit, and how long each fire stretch is stepped.
const RAISE_LIMIT = 60, FIRE_TRACE = 40;

const weapon = (name, lines, ready) => `actor ${name} : Weapon\n{\n${lines.map((l) => `\t${l}\n`).join("")}\tStates\n\t{\n\tReady:\n${ready.map((l) => `\t\t${l}\n`).join("")}` +
  `\tDeselect:\n\t\tPISG A 1 A_Lower\n\t\tLoop\n\tSelect:\n\t\tPISG A 1 A_Raise\n\t\tLoop\n\tFire:\n\t\tPISG C ${FIRE_TICS}\n\t\tGoto Ready\n\tSpawn:\n\t\tPIST A -1\n\t\tStop\n\t}\n}\n`;

// [Doruk-Aksoy] Each weapon: its class, what it must show, and how. A carry runs ahead, so the frame after a half-tic rest is the one passed through:
// the busy one passes its ready frame every 10th tic, the two jump weapons every tic, resting in B. The plain one, ready every tic in whole
// frames, shows how long a press takes to arrive; the busy one goes next, as a build without the window can still switch away from it.
export const WEAPONS = [
  { name: "ZxReadyPlain", kind: "plain", why: "a 1-tic ready frame", lines: [], ready: ["PISG A 1 A_WeaponReady", "Loop"] },
  { name: "ZxReadyBusy", kind: "busy", why: "a half-tic ready frame after a 9.5-tic busy frame", lines: [],
    ready: ["PISG B 9.5", "PISG A 0.5 A_WeaponReady", "Loop"] },
  { name: "ZxReadyJump", kind: "jump", why: "a half-tic ready frame and a jump", lines: [],
    ready: ["PISG B 0.5", "PISG A 0.5 A_WeaponReady", 'PISG A 0 A_Jump(256, "Ready")'] },
  { name: "ZxReadyJumpFast", kind: "jump", why: "a 1-tic ready frame at Ready speed 2 and a jump", lines: ['fua_AnimSpeed "Ready", 2', 'fua_MinAnimTics "Ready", 0'],
    ready: ["PISG B 1", "PISG A 1 A_WeaponReady", 'PISG A 0 A_Jump(256, "Ready")'] },
];
// [Doruk-Aksoy] The busy frame's tics left when fire is pressed, and its cycle: the first shot waits for the first ready frame after the press
// reaches the weapon, so a press that arrives after the busy frame ends (3, under the 4 tics fire takes to arrive) waits a whole cycle more.
export const BUSY_PRESSES = [6, 9, 3];
const BUSY_CYCLE = 10;
export const busyWait = (left, lag) => (left >= lag ? left : left + BUSY_CYCLE * Math.ceil((lag - left) / BUSY_CYCLE));

export const DECORATE = WEAPONS.map((w) => weapon(w.name, w.lines, w.ready)).join("\n");

export function buildReadyPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] This tic's weapon layer: its owner, frame number, tics left and height.
async function weaponNow(c) {
  const w = ((await c.rpc("player.layers", {}))?.layers || []).find((l) => l.layer === WEAPON);
  return { owner: w?.owner ?? null, offset: w?.offset ?? null, frame: w?.frame ?? null, tics: w?.tics ?? null, sy: w?.sy ?? null };
}

async function step(c) {
  await cap.stepTic(c);
  return weaponNow(c);
}

// [Doruk-Aksoy] Steps until the weapon shows a row that passes test, or limit tics pass; the row, or null.
async function stepUntil(c, test, limit) {
  for (let t = 0; t < limit; t++) {
    const row = await step(c);
    if (test(row)) return row;
  }
  return null;
}

// [Doruk-Aksoy] The tics each shot starts on, from a held-fire trace: a fire frame with its full time left.
export const shotStarts = (rows) => rows.flatMap((r, i) => (r.frame === FIRE_FRAME && r.tics === FIRE_TICS ? [i] : []));

// [Doruk-Aksoy] What is wrong with a jump weapon's held-fire trace: no shots, or shots not one fire frame apart, which a ready tic every tic gives.
export function jumpFaults(w, rows) {
  const starts = shotStarts(rows);
  if (starts.length < 4) return [`${w.why}: fired ${starts.length} times in ${rows.length} tics with fire held`];
  const off = starts.slice(1).map((s, i) => s - starts[i]).filter((d) => d !== FIRE_TICS);
  return off.length ? [`${w.why}: refired ${off.slice(0, 4).join(", ")} tics apart, not ${FIRE_TICS}`] : [];
}

// [Doruk-Aksoy] What is wrong with one busy press: the first shot came at other than the first ready frame the press could reach, or never.
export function busyFault(w, left, lag, waited) {
  const want = busyWait(left, lag);
  return waited === want ? [] : [`${w.why}: pressed with ${left} busy tics left, it fired ${waited === null ? "never" : `after ${waited}`}, not after ${want}`];
}

async function raise(c, w) {
  await cap.exec(c, `use ${w.name}`, { quietMs: 60 });
  return stepUntil(c, (r) => r.owner === w.name && r.sy < RAISED, RAISE_LIMIT);
}

async function judgeJump(c, w) {
  // [Doruk-Aksoy] At rest it shows B every tic, its ready frame passed through, whatever carry the last weapon left.
  const resting = [];
  for (let t = 0; t < 4; t++) resting.push((await step(c)).frame);
  if (resting.some((f) => f !== BUSY_FRAME)) return [`${w.why}: rested in frames ${resting.join(", ")}, not ${BUSY_FRAME} alone, so its ready frame was not passed through`];
  await cap.exec(c, "+attack", { quietMs: 60 });
  const rows = [];
  for (let t = 0; t < FIRE_TRACE; t++) rows.push(await step(c));
  await cap.exec(c, "-attack", { quietMs: 60 });
  return jumpFaults(w, rows);
}

// [Doruk-Aksoy] The tics a press takes to reach a weapon: on the plain weapon, ready every tic, the step its first shot starts on.
async function measureLag(c) {
  await cap.exec(c, "+attack", { quietMs: 60 });
  const rows = [];
  for (let t = 0; t < 20; t++) rows.push(await step(c));
  await cap.exec(c, "-attack", { quietMs: 60 });
  const first = shotStarts(rows)[0];
  return first === undefined ? null : first + 1;
}

async function judgeBusy(c, w, lag) {
  const faults = [];
  for (const left of BUSY_PRESSES) {
    // [Doruk-Aksoy] A busy frame entered past the ready frame, after the last one's end, as the one after a shot is entered from Fire.
    await stepUntil(c, (r) => r.frame === BUSY_FRAME && r.tics === 1, 2 * BUSY_CYCLE + FIRE_TICS);
    const at = await stepUntil(c, (r) => r.frame === BUSY_FRAME && r.tics === left, BUSY_CYCLE);
    if (!at) { faults.push(`${w.why}: never rested in its busy frame with ${left} tics left`); continue; }
    await cap.exec(c, "+attack", { quietMs: 60 });
    let waited = null;
    for (let t = 1; t <= 2 * BUSY_CYCLE + lag && waited === null; t++) if ((await step(c)).frame === FIRE_FRAME) waited = t;
    await cap.exec(c, "-attack", { quietMs: 60 });
    faults.push(...busyFault(w, left, lag, waited));
  }
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  // [Doruk-Aksoy] Given a few tics before any is used, since a weapon given and used in one tic is never raised.
  for (const w of WEAPONS) await cap.exec(c, `give ${w.name}`, { quietMs: 60 });
  await cap.waitTics(c, 5);
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const faults = [];
  let lag = null;
  for (const w of WEAPONS) {
    if (!(await raise(c, w))) { faults.push(`${w.name} never came up`); break; }
    if (w.kind === "plain") {
      lag = await measureLag(c);
      if (lag === null) { faults.push(`${w.why} never fired, so a press's lag is unknown`); break; }
    } else faults.push(...(w.kind === "jump" ? await judgeJump(c, w) : await judgeBusy(c, w, lag)));
  }
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: passed-through ready frames fired on their tic past a jump, by fraction and by speed, and a busy frame after one held fire until it ended`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticready", wad: buildReadyPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
