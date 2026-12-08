// [Doruk-Aksoy] A sky drawn from a SkyViewpoint turned 270 degrees, as ZDoom Wars' maps place theirs: exit 0 when the viewpoint every instance draws holds the angle its tic began at equal to its angle, which a snapshot mirror that never ticks left at 0, so the skybox turned by the frame's tic fraction.
//
// usage:  node scenarios/netskyspin.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const SKYBOX_ANGLE = 270;
export const SKYBOX_X = 8192;
export const SAMPLES = 20;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 256], [2, 512], [3, 768]]) m.thing({ x, y: 256, angle: 90, type });
  // [Doruk-Aksoy] Past fua_csnap_cull_far's 6000 units, as a skybox room usually is, where a mirror is not posed each frame.
  m.skyboxRoom(SKYBOX_X, 0, SKYBOX_ANGLE);
  return m;
}

export function buildSkyboxPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "mapinfo.txt", data: `map MAP01 "Skybox room"\n{\n}\n` },
  ]);
}

// [Doruk-Aksoy] Every copy of the viewpoint an instance holds, its mirror and its legacy copy alike, since the renderer draws the legacy copy's record with the mirror's position.
export function skyboxRows(actors) {
  return (actors || []).filter((a) => a.c === "SkyViewpoint");
}

// [Doruk-Aksoy] What is wrong with the viewpoint copies an instance held, one list a sample.
export function judgeRows(samples) {
  const empty = samples.filter((rows) => rows.length === 0).length;
  if (empty) return [`held no SkyViewpoint in ${empty} of ${samples.length} samples`];
  const rows = samples.flat();
  const faults = [];
  const turned = rows.filter((r) => Math.abs(r.angle - SKYBOX_ANGLE) > 0.01);
  if (turned.length) faults.push(`faced ${turned[0].angle} rather than ${SKYBOX_ANGLE}`);
  const stale = rows.filter((r) => r.pang !== undefined);
  if (stale.length) faults.push(`${stale[0].mirror ? "mirror" : "copy"} began ${stale.length} of ${rows.length} rows' tics at ${stale[0].pang} rather than its angle, so the skybox turns by the tic fraction`);
  return faults;
}

export async function sampleRows(c) {
  const samples = [];
  for (let k = 0; k < SAMPLES; k++) {
    const res = await c.rpc("world.actors", { all: true, mirrors: true });
    samples.push(skyboxRows(res && res.actors));
    await cap.waitTics(c, 2);
  }
  return samples;
}

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  await cap.waitTics(set.server.c, 35);
  for (const inst of [{ c: set.server.c, role: "server", player: -1 }, ...set.clients]) {
    const faults = judgeRows(await sampleRows(inst.c));
    const name = `${label} ${inst.role}${inst.player >= 0 ? ` player ${inst.player}` : ""}`;
    lines.push(faults.length ? `FAIL ${name}: the SkyViewpoint ${faults.join("; ")}` : `PASS ${name}: the SkyViewpoint holds its angle across each tic`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { fua_snap: 0 } },
  ...onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netskyspin", wad: buildSkyboxPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
