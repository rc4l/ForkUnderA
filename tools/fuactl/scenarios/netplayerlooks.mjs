// [Kaori-Chani] A client's CLIENTSIDE script gives another player an alpha, style, scale and
// translation: exit 0 when that client draws them till the server's own or the player's next body.
//
// usage:  node scenarios/netplayerlooks.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, PCD, ACSF, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const APROP = { Alpha: 3, RenderStyle: 4, Gravity: 15, ScaleX: 29, ScaleY: 30 };
// [Kaori-Chani] ACS's STYLE_Translucent, the client's own looks, and the alpha the server tells.
export const TRANSLUCENT = 64, OWN = { alpha: 0.25, sx: 2, sy: 1.5 }, SERVER_ALPHA = 0.75;
// [Kaori-Chani] How far a drawn alpha may sit from the one judged, the render word's 63rds.
export const ALPHA_SLACK = 1 / 64;
// [Kaori-Chani] The tics before a phase's reads, the reads and the tics between them.
export const SETTLE_TICS = 35, READS = 6, READ_GAP = 5;
// [Kaori-Chani] The player judged, the first to join, and the tics a body has to come back in.
export const PLAYER = 0, RESPAWN_TICS = 350;

const fixed = (v) => Math.round(v * 65536);
const setProp = (prop, v) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, prop,
  PCD.PUSHNUMBER, v, PCD.SETACTORPROPERTY];
// [Kaori-Chani] Each script makes the player its activator, so no TID has to reach a client.
const onPlayer = (code) => [...callFunc(ACSF.SetActivatorToPlayer, [PLAYER]), PCD.DROP, ...code,
  PCD.TERMINATE];

// [Kaori-Chani] Script 1 is the server's alpha, 2 the client's own looks, and 3 the server's
// gravity, a change that names no look.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: onPlayer(setProp(APROP.Alpha, fixed(SERVER_ALPHA))) },
  { number: 2, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET,
    code: onPlayer([...setProp(APROP.RenderStyle, TRANSLUCENT),
      ...setProp(APROP.Alpha, fixed(OWN.alpha)), ...setProp(APROP.ScaleX, fixed(OWN.sx)),
      ...setProp(APROP.ScaleY, fixed(OWN.sy)),
      ...callSpecial(SPECIAL.Thing_SetTranslation, [0, 1])]) },
  { number: 3, type: SCRIPT.CLOSED, code: onPlayer(setProp(APROP.Gravity, fixed(0.5))) },
];

export function buildLooksMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[512, 64], [576, 64], [640, 64]]);
  return m;
}

export function buildLooksPk3() {
  const behavior = acsScripts(SCRIPTS);
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", buildLooksMap(), { behavior })) }]);
}

// [Kaori-Chani] The player's row as a client draws them: their mirror at level 3, else their pawn.
export function playerRow(rows, level3) {
  const theirs = (rows || []).filter((r) => r.player === PLAYER);
  return theirs.find((r) => !!r.mirror === level3) ?? null;
}

const LOOKS = ["alpha", "style", "sx", "sy", "tr"];
export const looksOf = (row) => (row ? Object.fromEntries(LOOKS.map((k) => [k, row[k]])) : null);

// [Kaori-Chani] What one read gets wrong against `want`, whose `not` names looks that must differ
// from the ones given.
export function readFaults(looks, want) {
  if (!looks) return ["no player"];
  const off = (k) => ((k === "alpha") ? (Math.abs(looks[k] - want[k]) > ALPHA_SLACK)
    : (Math.abs(looks[k] - want[k]) > 0.01));
  return LOOKS.flatMap((k) => ((want.not?.includes(k) ? !off(k) : off(k))
    ? [`${k} ${looks[k]}, ${want.not?.includes(k) ? "still the server's" : `not ${want[k]}`}`]
    : []));
}

// [Kaori-Chani] A phase's faults, each kind once with the reads it came in.
export function phaseFaults(phase, reads, want) {
  const byFault = new Map();
  reads.forEach((looks, n) => {
    for (const f of readFaults(looks, want)) byFault.set(f, [...(byFault.get(f) ?? []), n]);
  });
  return [...byFault].map(([f, ns]) =>
    `${phase}: ${f} in reads ${ns.join(",")} of ${reads.length}`);
}

// [Kaori-Chani] The player as the observer draws them: before its script, after it, on a mirror
// made again, after the server's gravity and its alpha, and on their next body.
export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics,
    rows = (m) => actorRows(m.c, { mirrors: 1 }) } = deps;
  const sc = set.server.c;
  const [player, observer] = set.clients;
  const level3 = atLevel3(opts.config);
  const read = async (m, mirror) => looksOf(playerRow(await rows(m), mirror));
  const faults = [];
  const phase = async (name, want) => {
    const reads = [];
    for (let n = 0; n < READS; n++) {
      reads.push(await read(observer, level3));
      await waitTics(sc, READ_GAP);
    }
    faults.push(...phaseFaults(name, reads, want));
    return reads.find((l) => l) ?? null;
  };
  await waitTics(sc, SETTLE_TICS);
  const before = await read(observer, level3);
  if (!before) return result(label, [`${who(observer)} draws no player before the script`]);
  await exec(observer.c, "puke 2", { quietMs: 100 });
  await waitTics(sc, 2);
  const seen = await phase("its own looks", { ...before, ...OWN, not: ["style", "tr"] });
  // [Kaori-Chani] From here on the style and translation it drew first are the ones to keep.
  const mine = { ...before, ...OWN, ...(seen && { style: seen.style, tr: seen.tr }) };
  if (level3) {
    const reply = await exec(observer.c, "fua_csnap_remake", { quietMs: 100 });
    if (!/mirrors dropped/.test(reply)) faults.push(`the remake dropped nothing ("${reply}")`);
    await waitTics(sc, 5);
    await phase("on a mirror made again", mine);
  }
  await exec(sc, "puke 3", { quietMs: 100 });
  await waitTics(sc, SETTLE_TICS);
  await phase("after the server's gravity", mine);
  await exec(sc, "puke 1", { quietMs: 100 });
  await waitTics(sc, SETTLE_TICS);
  await phase("after the server's alpha", { ...mine, alpha: SERVER_ALPHA });
  // [Kaori-Chani] The server's own copy, which no client's script reached.
  faults.push(...phaseFaults("the server's copy", [await read(set.server, false)],
    { ...before, alpha: SERVER_ALPHA }));
  if (!(await comeBack(set, player, { exec, waitTics, rows })))
    faults.push(`the player had no new body within ${RESPAWN_TICS} tics`);
  else {
    await waitTics(sc, SETTLE_TICS);
    await phase("on their next body", before);
  }
  return result(label, faults, `${who(observer)} draws its own looks on the player till the `
    + "server's alpha, and none of them on their next body");
}

// [Kaori-Chani] The player dies and presses use till the server has them alive again; false where
// it never saw them dead or never alive after.
export async function comeBack(set, player, { exec, waitTics, rows }) {
  const sc = set.server.c;
  const health = async () => playerRow(await rows(set.server), false)?.health ?? 0;
  await exec(player.c, "kill", { quietMs: 100 });
  let died = false;
  for (let tics = 0; tics < RESPAWN_TICS; tics += 10) {
    const now = await health();
    if (died && (now > 0)) return true;
    died ||= now <= 0;
    if (died) {
      await exec(player.c, "+use", { quietMs: 60 });
      await exec(player.c, "-use", { quietMs: 60 });
    }
    await waitTics(sc, 10);
  }
  return false;
}

// [Kaori-Chani] Level 3, and a legacy netgame as the control.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netplayerlooks", wad: buildLooksPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
