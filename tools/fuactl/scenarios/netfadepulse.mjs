// [Kaori-Chani] A pulsing actor and a stealth actor a server's script hurts every second, hosted
// with a player and an observer.
// [Kaori-Chani] Exit 0 when each client's mirror alpha stays inside the range the server's reads
// span, from three batches before to the next, widened by their largest step and a 63rd.
// [Kaori-Chani] And when the server's dirty census counts at most one render record per anchor,
// the pulse's once and the fade's at each hit, where the alpha alone once sent one every tic.
//
// usage:  node scenarios/netfadepulse.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const ROOM = {
  heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
  lightlevel: 192,
};
const WALL = { texturemiddle: "BROWN1" };
const PULSE = 20143, STEALTH = 20144;
export const PULSE_TID = 1, STEALTH_TID = 2;
export const PULSE_CLASS = "ZXFadePulse", STEALTH_CLASS = "ZXFadeStealth";

// [Kaori-Chani] One still frame each, so the render word is the only group their alpha dirties.
// [Kaori-Chani] The stealth actor is too healthy to die of a hit.
export const DECORATE = `Actor ${PULSE_CLASS} ${PULSE}
{
  Radius 16
  Height 56
  +NOGRAVITY
  +VISIBILITYPULSE
  RenderStyle Translucent
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}

Actor ${STEALTH_CLASS} ${STEALTH}
{
  Radius 16
  Height 56
  Health 100000
  +SHOOTABLE
  +NOGRAVITY
  +NOBLOOD
  +STEALTH
  RenderStyle Translucent
  Alpha 0
  States
  {
  Spawn:
    BAL2 A -1
    Stop
  }
}
`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
  m.thing({ x: 384, y: 320, angle: 270, type: PULSE, id: PULSE_TID });
  m.thing({ x: 640, y: 320, angle: 270, type: STEALTH, id: STEALTH_TID });
  for (const [type, x] of [[1, 384], [2, 512], [3, 640]]) m.thing({ x, y: 64, angle: 90, type });
  return m;
}

// [Kaori-Chani] Script 1 hurts the stealth actor by one point.
// [Kaori-Chani] P_DamageMobj answers by setting it opaque to fade back out.
export const SCRIPTS = [{
  open: false, number: 1,
  code: [...callSpecial(SPECIAL.Thing_Damage, [STEALTH_TID, 1, 0]), PCD.TERMINATE],
}];

export function buildNetFadePulsePk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: `map MAP01 "Fade and pulse room"\n{\n}\n` },
  ]);
}

// [Kaori-Chani] Long enough for the mirrors and the pulse's anchor to be told before the census.
export const SETTLE_TICS = 70;
// [Kaori-Chani] Four hits a second apart, each fade 24 tics, read as fast as the bridges answer.
export const HITS = 4, HIT_TICS = 35;
// [Kaori-Chani] A batch is about two tics, and a mirror a batch or two behind on loopback.
// [Kaori-Chani] A hit's read lands a moment apart, drawn to the 63rd or exactly.
export const LAG_READS = 3, TOLERANCE = 1 / 63 + 1e-6;
// [Kaori-Chani] Render records over the window: the pulse's anchor at most once, the fade's once a
// hit, and one spare each.
export const PULSE_RENDER_MAX = 2, STEALTH_RENDER_MAX = HITS + 1;

// [Kaori-Chani] One instance's alpha of a class, its mirror's under the snapshot, null for none.
export function alphaOf(actors, cls, mirror = false) {
  const r = (actors || []).find((row) => row.c === cls && (!mirror || row.mirror === 1));
  return r ? (r.alpha ?? 1) : null;
}

// [Kaori-Chani] The reads where a client's alpha is outside the range the server's reads span.
// [Kaori-Chani] The range runs from LAG_READS batches before to the next, widened by their largest
// step for a bounce or flash between two reads.
// [Doruk-Aksoy] Reads before from are history only, so the first judged read has the server's reads before it.
export function judgeTrack(server, client, { lag = LAG_READS, tolerance = TOLERANCE, from = 0 } = {}) {
  const faults = [];
  for (let i = from; i < client.length; ++i) {
    const a = client[i];
    if (a === null) { faults.push(`read ${i}: no mirror`); continue; }
    const near = server.slice(Math.max(0, i - lag), i + 2).filter((s) => s !== null);
    const steps = near.slice(1).map((s, k) => Math.abs(s - near[k]));
    const slack = Math.max(0, ...steps) + tolerance;
    const inside = near.length > 0
      && a >= Math.min(...near) - slack && a <= Math.max(...near) + slack;
    if (!inside) {
      const shown = near.map((s) => s.toFixed(4)).join("/") || "none";
      faults.push(`read ${i}: alpha ${a.toFixed(4)}, server ${shown}`);
    }
  }
  return faults;
}

// [Kaori-Chani] A class's records of one group from a fua_snap_dirtyclasses listing, else 0.
export function groupRecords(text, cls, group = "render") {
  const line = String(text || "").split(/\r?\n/).find((l) => l.trim().split(/\s+/)[0] === cls);
  const m = line && new RegExp(`\\b${group} (\\d+) \\(`).exec(line);
  return m ? Number(m[1]) : 0;
}

const ticNow = async (c) => cap.ticOf(await c.rpc("sim.tic"));
const census = async (sc) => cap.exec(sc, "fua_snap_dirtyclasses ZXFade", { quietMs: 300 });
// [Kaori-Chani] Whether a listing named classes, as a census that tallied nothing reads 0 records.
export const censusAnswered = (text) => /fua_snap_dirtyclasses: [1-9]\d* classes listed/
  .test(String(text || ""));

export async function judgeNetplay(set, label = "MAP01", _opts = {}, deps = {}) {
  const { rows = actorsOf } = deps;
  const sc = set.server.c;
  const members = [{ name: "server", c: sc, extra: {}, mirror: false },
    ...set.clients.map((c) => ({
      name: `${c.role} player ${c.player}`, c: c.c, extra: { mirrors: 1 }, mirror: true,
    }))];
  const classes = [PULSE_CLASS, STEALTH_CLASS];
  const reads = new Map(members.map((m) => [m.name, new Map(classes.map((k) => [k, []]))]));
  // [Kaori-Chani] Every member read at once, so a batch's reads fall within a tic or two.
  const sample = async () => {
    const got = await Promise.all(members.map(async (m) => rows(m.c, m.extra)));
    members.forEach((m, i) => classes.forEach((k) => {
      reads.get(m.name).get(k).push(alphaOf(got[i], k, m.mirror));
    }));
  };
  await cap.waitTics(sc, SETTLE_TICS);
  const before = await census(sc);
  // [Doruk-Aksoy] History for the first hit's reads, as a client a batch behind needs the server's reads before them.
  for (let r = 0; r < LAG_READS; ++r) await sample();
  for (let h = 0; h < HITS; ++h) {
    // [Kaori-Chani] No wait for quiet, whose 220 ms is eight tics of the fade before a read.
    await cap.exec(sc, "puke 1", { quietMs: 0 });
    const until = (await ticNow(sc)) + HIT_TICS;
    while ((await ticNow(sc)) < until) await sample();
  }
  const after = await census(sc);
  const lines = [];
  const serverReads = reads.get("server");
  for (const m of members.slice(1)) {
    for (const k of classes) {
      const mine = reads.get(m.name).get(k);
      const f = judgeTrack(serverReads.get(k), mine, { from: LAG_READS });
      lines.push(f.length
        ? `FAIL ${label} ${m.name} ${k}: ${f.length} of ${mine.length - LAG_READS} reads off the server's: `
          + f.slice(0, 6).join("; ")
        : `PASS ${label} ${m.name} ${k}: its mirror's alpha kept to the server's over `
          + `${mine.length - LAG_READS} reads`);
    }
  }
  if (!censusAnswered(after))
    lines.push(`FAIL ${label} server: the dirty census listed no class, so it counted nothing`);
  for (const [k, max] of [[PULSE_CLASS, PULSE_RENDER_MAX], [STEALTH_CLASS, STEALTH_RENDER_MAX]]) {
    const n = groupRecords(after, k) - groupRecords(before, k);
    const fades = groupRecords(after, k, "fade") - groupRecords(before, k, "fade");
    const counts = `${n} render records (${fades} fade) over ${HITS} hits`;
    lines.push(n > max
      ? `FAIL ${label} server ${k}: ${counts}, more than ${max}, as when the alpha alone sends `
        + "one every tic"
      : `PASS ${label} server ${k}: ${counts}, at most ${max}`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const actorsOf = async (c, extra = {}) =>
  (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

// [Kaori-Chani] The snapshot netcode at levels 2 and 3, where what a client draws is a mirror.
// [Kaori-Chani] A legacy client runs each pulse from its own spawn, in its own phase.
// [Kaori-Chani] Each turns the dirty census on, as it tallies only under fua_snap_classcensus.
export const CONFIGS = [
  { name: "snap", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_classcensus: 1 } },
  {
    name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_classcensus: 1 },
  },
];

runScenarioIfMain(import.meta.url, () => ({
  name: "netfadepulse", wad: buildNetFadePulsePk3(), maps: ["MAP01"], configs: CONFIGS,
  judgeNetplay,
}), compareNetplay);
