// [Kaori-Chani] An Alpha 0 orb one client's CLIENTSIDE script gives alpha, scale and a translation:
// exit 0 when it keeps them through a server change, the other client the server's, till alpha 0.5.
//
// usage:  node scenarios/netclientalpha.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const ORB = "ZxOrb", ORB_ED = 20495, ORB_TID = 30;
export const APROP = { Alpha: 3, Gravity: 15, ScaleX: 29 };
// [Kaori-Chani] The client's own looks, and the alpha the server tells last.
export const OWN = { alpha: 1, sx: 2 }, SERVER_ALPHA = 0.5;
// [Kaori-Chani] How far a drawn alpha may sit from the one judged, the render word's 63rds.
export const ALPHA_SLACK = 1 / 64;
// [Kaori-Chani] The tics before a phase's reads, and each phase's reads and the tics between them.
export const SETTLE_TICS = 35, READ_GAP = 10, READS = { own: 10, unrelated: 6, server: 4 };

export const DECORATE = `
Actor ${ORB} ${ORB_ED}
{
  Radius 8
  Height 16
  RenderStyle Translucent
  Alpha 0
  +NOGRAVITY
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}
`;

const fixed = (v) => Math.round(v * 65536);
const setProp = (prop, v) => [PCD.PUSHNUMBER, ORB_TID, PCD.PUSHNUMBER, prop,
  PCD.PUSHNUMBER, fixed(v), PCD.SETACTORPROPERTY];

// [Kaori-Chani] Script 1 is the server's alpha, 2 the client's own looks, its translation the
// activator's, and 3 the server's gravity, a props change that names no look.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...setProp(APROP.Alpha, SERVER_ALPHA), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET,
    code: [...setProp(APROP.Alpha, OWN.alpha), ...setProp(APROP.ScaleX, OWN.sx),
      ...callSpecial(SPECIAL.Thing_SetTranslation, [ORB_TID, -1]), PCD.TERMINATE] },
  { number: 3, type: SCRIPT.CLOSED, code: [...setProp(APROP.Gravity, 0.5), PCD.TERMINATE] },
];

export const ORB_SPOT = [512, 384];

export function buildOrbMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[512, 64], [576, 64], [640, 64]]);
  m.thing({ x: ORB_SPOT[0], y: ORB_SPOT[1], angle: 0, type: ORB_ED, id: ORB_TID });
  return m;
}

export function buildOrbPk3() {
  const behavior = acsScripts(SCRIPTS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildOrbMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A row's looks as the judge reads them, or null for no row.
export const looksOf = (row) => (row ? { alpha: row.alpha, sx: row.sx, tr: row.tr } : null);

// [Kaori-Chani] What one read of a client's orb gets wrong against `want`, { alpha, sx, tr }, where
// tr "own" is the client's own translation, nonzero and `own` where that is known.
export function readFaults(looks, want, own) {
  if (!looks) return ["no orb"];
  const faults = [];
  if (Math.abs(looks.alpha - want.alpha) > ALPHA_SLACK)
    faults.push(`alpha ${looks.alpha.toFixed(3)}, not ${want.alpha}`);
  if (Math.abs(looks.sx - want.sx) > 0.01)
    faults.push(`scale ${looks.sx.toFixed(3)}, not ${want.sx}`);
  const trWrong = (want.tr === "own")
    ? ((looks.tr === 0) || ((own !== undefined) && (looks.tr !== own)))
    : (looks.tr !== want.tr);
  if (trWrong)
    faults.push(`translation ${looks.tr}, not ${want.tr === "own" ? "its own" : want.tr}`);
  return faults;
}

// [Kaori-Chani] A phase's faults on one client, each kind once with the reads it came in.
export function phaseFaults(phase, reads, want, own) {
  const byFault = new Map();
  reads.forEach((looks, n) => {
    for (const f of readFaults(looks, want, own)) byFault.set(f, [...(byFault.get(f) ?? []), n]);
  });
  return [...byFault].map(([f, ns]) =>
    `${phase}: ${f} in reads ${ns.join(",")} of ${reads.length}`);
}

// [Kaori-Chani] The orb's row among a machine's rows, its mirror at level 3, else its copy.
export function orbRow(rows) {
  const orbs = (rows || []).filter((r) => r.c === ORB);
  return orbs.find((r) => r.mirror) ?? orbs[0] ?? null;
}

// [Kaori-Chani] Each client's orb read before its own script, after it, after the server's
// gravity and after the server's alpha, and the server's alpha last.
export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics,
    rows = (m) => actorRows(m.c, { mirrors: 1 }) } = deps;
  const sc = set.server.c;
  const [own] = set.clients;
  const faults = [];
  const none = { alpha: 0, sx: 1, tr: 0 };
  const mine = { alpha: OWN.alpha, sx: OWN.sx, tr: "own" };
  const told = { alpha: SERVER_ALPHA, sx: OWN.sx, tr: "own" };
  // [Kaori-Chani] The client's own translation, the first nonzero one it read after its script.
  let ownTr;
  const phase = async (name, count, wants) => {
    const reads = new Map(set.clients.map((m) => [m, []]));
    for (let n = 0; n < count; n++) {
      for (const m of set.clients) reads.get(m).push(looksOf(orbRow(await rows(m))));
      await waitTics(sc, READ_GAP);
    }
    if (wants(own).tr === "own") ownTr ??= reads.get(own).find((l) => l && l.tr)?.tr;
    for (const m of set.clients) {
      faults.push(...phaseFaults(name, reads.get(m), wants(m), ownTr)
        .map((f) => `${who(m)}: ${f}`));
    }
  };
  await waitTics(sc, SETTLE_TICS);
  await phase("before", 1, () => none);
  await exec(own.c, "puke 2", { quietMs: 100 });
  await waitTics(sc, 2);
  await phase("its own looks", READS.own, (m) => (m === own ? mine : none));
  await exec(sc, "puke 3", { quietMs: 100 });
  await waitTics(sc, SETTLE_TICS);
  await phase("after the gravity", READS.unrelated, (m) => (m === own ? mine : none));
  await exec(sc, "puke 1", { quietMs: 100 });
  await waitTics(sc, SETTLE_TICS);
  await phase("after the server's alpha", READS.server,
    (m) => (m === own ? told : { ...none, alpha: SERVER_ALPHA }));
  const server = looksOf(orbRow(await rows(set.server)));
  if (!server || (Math.abs(server.alpha - SERVER_ALPHA) > ALPHA_SLACK))
    faults.push(`the server: alpha ${server?.alpha ?? "no orb"}, not ${SERVER_ALPHA}`);
  return result(label, faults, `${who(own)} draws its own alpha, scale and translation through a `
    + `gravity change, the other the server's, and both the server's alpha ${SERVER_ALPHA}`);
}

// [Kaori-Chani] Legacy, which tells a look only when the server's changes, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientalpha", wad: buildOrbPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
