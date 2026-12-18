// [Kaori-Chani] A spinner whose angle, pitch, roll, scale and alpha change each tic, under the
// three blend flags: exit 0 when each client's world.actors shows each judged value blending from
// the tic before, in at least 16 of 20 reads, and the unflagged twin blending from nothing.
//
// usage:  node scenarios/netinterplooks.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const SPINNER = "ZxSpinner", SPINNER_ED = 20451;
export const PLAIN = "ZxPlainSpinner", PLAIN_ED = 20452;
// [Kaori-Chani] Each tic's step, each clear of what the wire keeps: pitch in about 1.4 degrees,
// scale in 1/256 and the render word's alpha in 63rds.
export const STEP = { angle: 10, roll: 10, pitch: 3, scale: 0.01, alpha: 0.0317 };
// [Kaori-Chani] How far a read's blend may sit from one tic's step: degrees for the angles, else
// the band a scale or alpha's size must fall in.
export const SLACK = { angle: 1, roll: 1, pitch: 1.5 };
export const SCALE_BAND = [0.005, 0.015], ALPHA_BAND = [0.4 * STEP.alpha, 1.6 * STEP.alpha];
export const VALUES = ["angle", "pitch", "roll", "scale", "alpha"];
// [Kaori-Chani] The reads, the tics between them, and the reads each judged value must pass.
export const READS = 20, GAP_TICS = 3, BAR = 16;
const SETTLE_TICS = 35;

// [Kaori-Chani] One spinner's states: each tic it turns and rolls, and its pitch, scale and alpha
// run one way, then back when its alpha reaches 0.3 or 0.9.
const spinStates = (alpha) => `
  Spawn:
  Down:
    ELEC A 0 A_SetAngle(angle + ${STEP.angle})
    ELEC A 0 A_SetRoll(roll + ${STEP.roll})
    ELEC A 0 A_SetPitch(pitch + ${STEP.pitch})
    ELEC A 0 A_SetScale(scalex + ${STEP.scale})
    ELEC A 1 A_SetTranslucent(alpha - ${alpha})
    ELEC A 0 A_JumpIf(alpha < 0.3, "Up")
    Loop
  Up:
    ELEC A 0 A_SetAngle(angle + ${STEP.angle})
    ELEC A 0 A_SetRoll(roll + ${STEP.roll})
    ELEC A 0 A_SetPitch(pitch - ${STEP.pitch})
    ELEC A 0 A_SetScale(scalex - ${STEP.scale})
    ELEC A 1 A_SetTranslucent(alpha + ${alpha})
    ELEC A 0 A_JumpIf(alpha > 0.9, "Down")
    Loop`;

const spinner = (name, ednum, flags) => `
Actor ${name} ${ednum}
{
  Radius 16
  Height 56
  RenderStyle Translucent
  Alpha 0.9
  +NOGRAVITY
  +ROLLSPRITE${flags}
  States
  {${spinStates(STEP.alpha)}
  }
}
`;

export const DECORATE = spinner(SPINNER, SPINNER_ED,
  "\n  +INTERPOLATEANGLES\n  +INTERPOLATESCALE\n  +INTERPOLATEALPHA")
  + spinner(PLAIN, PLAIN_ED, "");

// [Kaori-Chani] The two spinners stand side by side north of the starts, which face them.
export const SPINNER_SPOT = [448, 448], PLAIN_SPOT = [576, 448];

export function buildLooksMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[512, 64], [576, 64], [640, 64]]);
  m.thing({ x: SPINNER_SPOT[0], y: SPINNER_SPOT[1], angle: 0, type: SPINNER_ED });
  m.thing({ x: PLAIN_SPOT[0], y: PLAIN_SPOT[1], angle: 0, type: PLAIN_ED });
  return m;
}

export function buildLooksPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildLooksMap())) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A turn in degrees, held within -180..180.
export const wrap180 = (d) => ((((d + 180) % 360) + 360) % 360) - 180;
const within = (x, [lo, hi]) => x >= lo && x <= hi;

// [Kaori-Chani] Each of a read's values less its `from`, the shown alpha's where the row lists one,
// or null for a row with no `from`.
export function blendDeltas(row) {
  const from = row?.from;
  if (!from) return null;
  return {
    angle: wrap180(row.angle - from.angle),
    roll: wrap180((row.roll ?? 0) - from.roll),
    pitch: wrap180((row.pitch ?? 0) - from.pitch),
    scale: row.dsx - from.sx,
    alpha: (row.valpha ?? row.alpha) - from.alpha,
  };
}

// [Kaori-Chani] Which of a read's values blend from one tic's step back, or null for a row with no
// `from`; the pitch, scale and alpha by size, as they run both ways.
export function blendsFromTicBefore(row) {
  const d = blendDeltas(row);
  if (!d) return null;
  return {
    angle: Math.abs(d.angle - STEP.angle) <= SLACK.angle,
    roll: Math.abs(d.roll - STEP.roll) <= SLACK.roll,
    pitch: Math.abs(Math.abs(d.pitch) - STEP.pitch) <= SLACK.pitch,
    scale: within(Math.abs(d.scale), SCALE_BAND),
    alpha: within(Math.abs(d.alpha), ALPHA_BAND),
  };
}

// [Kaori-Chani] One value's current - from in each read, in order, "-" for a read with no `from`.
export function deltaList(reads, v) {
  const places = (v === "scale" || v === "alpha") ? 3 : 1;
  return reads.map((r) => {
    const d = blendDeltas(r);
    return d ? d[v].toFixed(places) : "-";
  }).join(" ");
}

// [Kaori-Chani] Each value's count of reads that blend from the tic before, a read with no
// flagged row or no `from` counting for none.
export function blendCounts(reads) {
  const counts = Object.fromEntries(VALUES.map((v) => [v, 0]));
  for (const row of reads) {
    const blends = blendsFromTicBefore(row);
    if (blends) for (const v of VALUES) if (blends[v]) counts[v] += 1;
  }
  return counts;
}

// [Kaori-Chani] A client's five counts of reads that blend from the tic before, as its FAIL and
// PASS lines give them.
export function countsText(flagged) {
  const counts = blendCounts(flagged);
  return VALUES.map((v) => `${v} ${counts[v]}/${flagged.length}`).join(", ");
}

// [Kaori-Chani] A client's faults: a judged value under the bar, with all five counts and its
// current - from in each read, and an unflagged twin that lists `from` or never turned.
export function looksFaults(flagged, plain, judged) {
  const faults = [];
  const counts = blendCounts(flagged);
  const short = judged.filter((v) => counts[v] < BAR);
  if (short.length) {
    faults.push(`${SPINNER} blends from the tic before in ${countsText(flagged)}; under ${BAR} in `
      + short.join(", "));
    for (const v of short)
      faults.push(`${SPINNER}'s ${v}, current - from by read: ${deltaList(flagged, v)}`);
  }
  if (plain.some((r) => r?.from)) faults.push(`${PLAIN} lists a \`from\`, with no blend flag`);
  for (const v of ["angle", "roll"]) {
    if (new Set(plain.map((r) => r?.[v] ?? 0)).size < 2)
      faults.push(`${PLAIN}'s ${v} never turned across the reads`);
  }
  return faults;
}

// [Kaori-Chani] The clients in the order a read takes them, the first changing each read, as the
// first read after the server's tic lands with its packet.
export function readOrder(clients, n) {
  return (n % 2 === 0) ? clients : [...clients].reverse();
}

// [Kaori-Chani] At legacy the scale, alpha and roll a packet sets land mid-tic, so only the angle
// and pitch, which a client runs itself, are held to the bar there.
export const JUDGED = { legacy: ["angle", "pitch"], snap3: VALUES, snap3jitter: VALUES };

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const faults = [];
  const judged = JUDGED[config?.name] ?? VALUES;
  const reads = new Map(set.clients.map((m) => [m, { flagged: [], plain: [] }]));
  await cap.waitTics(sc, SETTLE_TICS);
  for (let n = 0; n < READS; n++) {
    for (const m of readOrder(set.clients, n)) {
      const rows = await actorRows(m.c, { all: true });
      reads.get(m).flagged.push(rows.find((r) => r.c === SPINNER) ?? null);
      reads.get(m).plain.push(rows.find((r) => r.c === PLAIN) ?? null);
    }
    await cap.waitTics(sc, GAP_TICS);
  }
  for (const m of set.clients) {
    const { flagged, plain } = reads.get(m);
    faults.push(...looksFaults(flagged, plain, judged).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "every client blends each judged value from the tic before: "
    + set.clients.map((m) => `${who(m)} ${countsText(reads.get(m).flagged)}`).join("; "));
}

// [Kaori-Chani] Each client's packets held up to this many ms, more than a tic, so records arrive
// none in one tic and two in the next.
export const JITTER_MS = 40;

// [Kaori-Chani] Legacy, where each client's own copy ticks, level 3, where a mirror never does,
// and level 3 with each client's packets jittered, its clients logging the tic their looks show.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3jitter", players: 1, observers: 1, jitter: String(JITTER_MS),
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 },
    clientCvars: { fua_snap_debug_jumplog: 1 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netinterplooks", wad: buildLooksPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
