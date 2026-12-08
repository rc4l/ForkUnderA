// [Doruk-Aksoy] A monster's drop that jumps to Stop in the tic it spawns, as ZDoom Wars' hero mana does when the game gives none: exit 0 when no client keeps a copy of it, which level 2 left standing, since its spawn went legacy, the server's jump was suppressed, and no snapshot ever carried it.
//
// usage:  node scenarios/netdropstop.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const DROP = "ZxStopDrop";
export const DROPPER = "ZxDropper";
export const DROPPER_TYPE = 30010;
export const DROPPERS = [[384, 640], [512, 640], [640, 640], [768, 640]];

// [Doruk-Aksoy] The drop's jump is A_JumpIf, which a client skips for a networked actor and waits for the server's frame.
export const DECORATE = `actor ${DROP} : CustomInventory\n{\n  States\n  {\n  Spawn:\n    BON1 A 0\n    BON1 A 0 A_JumpIf(1, "Gone")\n    BON1 A 600\n    Stop\n  Gone:\n    TNT1 A 0\n    Stop\n  }\n}\n`
  + `actor ${DROPPER} : ZombieMan ${DROPPER_TYPE}\n{\n  DropItem "${DROP}"\n}\n`;

export function buildDropStopPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 256], [2, 512], [3, 768]]) m.thing({ x, y: 128, angle: 90, type });
  for (const [x, y] of DROPPERS) m.thing({ x, y, angle: 270, type: DROPPER_TYPE, ambush: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "DECORATE", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] What is wrong with an instance's world after the kill: a drop the server no longer holds, and on the server a dropper still standing (a level-2 client's hidden legacy copy keeps the health it last had).
export function judgeDrops(actors, { server = false } = {}) {
  const rows = actors || [];
  const faults = [];
  const alive = rows.filter((a) => a.c === DROPPER && a.health > 0).length;
  if (server && alive) faults.push(`${alive} of ${DROPPERS.length} droppers still stand`);
  const drops = rows.filter((a) => a.c === DROP);
  if (drops.length) faults.push(`it keeps ${drops.length} ${DROP} the server stopped in the tic it spawned (sprite ${drops[0].sprite})`);
  return faults;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 35);
  await exec(set.server.c, "kill monsters", { quietMs: 40 });
  // [Doruk-Aksoy] A zombieman drops on its third death frame, ten tics in.
  await waitTics(set.server.c, 70);
  const lines = [];
  let failed = 0;
  const server = await set.server.c.rpc("world.actors", { all: true });
  const sv = result(`${label} server`, judgeDrops(server && server.actors, { server: true }), "every dropper died and its drop stopped");
  lines.push(sv.line);
  failed += sv.failed;
  for (const inst of set.clients) {
    const res = await inst.c.rpc("world.actors", { all: true, mirrors: true });
    const r = result(`${label} ${inst.role} player ${inst.player}`, judgeDrops(res && res.actors), "it keeps no drop the server stopped");
    lines.push(r.line);
    failed += r.failed;
  }
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { fua_snap: 0 } },
  ...onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdropstop", wad: buildDropStopPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
