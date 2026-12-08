// [Doruk-Aksoy] A server's ACS spawn of a client-side actor with a TID, as ZDoom Wars' damage numbers carry the damage in theirs: exit 0 when every client's copy holds the TID before its first state reads it, which the snapshot's cosmetic event dropped, so the mod drew 500 for every hit.
//
// usage:  node scenarios/netspawntid.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Negative, as a damage less 500 is.
export const PROBE_TID = -490;
export const PROBE = "ZxTidProbe";
export const SPAWNS = 4;
const fixed = (v) => Math.round(v * 65536);

// [Doruk-Aksoy] Its first state shows BAL2 when it holds the TID and BAL1 when it does not.
export const DECORATE = `actor ${PROBE}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n`
  + `    TNT1 A 0 NoDelay A_JumpIf(tid == ${PROBE_TID}, "Kept")\n    BAL1 A 3000\n    Stop\n  Kept:\n    BAL2 A 3000\n    Stop\n  }\n}\n`;

export function buildSpawnTidPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 256], [2, 512], [3, 768]]) m.thing({ x, y: 256, angle: 90, type });
  // [Doruk-Aksoy] Script 1, which the server's puke runs: SpawnForced(probe, 512, 640, 32, PROBE_TID).
  const spawn = [...callFunc(ACSF.SpawnForced, [0, fixed(512), fixed(640), fixed(32), PROBE_TID, 0]), PCD.DROP, PCD.TERMINATE];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: spawn, open: false, number: 1 }], [PROBE]) })) },
    { name: "DECORATE", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] What is wrong with the probes one instance held: none at all, or any that read no TID.
export function judgeProbes(actors) {
  const probes = (actors || []).filter((a) => a.c === PROBE);
  if (probes.length === 0) return ["held no probe"];
  const lost = probes.filter((a) => !String(a.sprite).startsWith("BAL2"));
  return lost.length ? [`${lost.length} of ${probes.length} probes read no TID (sprite ${lost[0].sprite})`] : [];
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 35);
  for (let k = 0; k < SPAWNS; k++) {
    await exec(set.server.c, "puke 1", { quietMs: 40 });
    await waitTics(set.server.c, 5);
  }
  await waitTics(set.server.c, 20);
  const lines = [];
  let failed = 0;
  for (const inst of set.clients) {
    const res = await inst.c.rpc("world.actors", { all: true });
    const r = result(`${label} ${inst.role} player ${inst.player}`, judgeProbes(res && res.actors), `every probe held TID ${PROBE_TID} from its first state`);
    lines.push(r.line);
    failed += r.failed;
  }
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { fua_snap: 0 } },
  ...onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspawntid", wad: buildSpawnTidPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
