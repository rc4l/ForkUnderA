// [MGOOOOOO] A client's demo played back past where its answers to the server's snapshots, which a playback sends to nobody, had filled the packet they are written to: exit 0 when the playback comes to
// the recording's end with no overflow in its log. A busy map, whose snapshots take several datagrams each, gets there in under a minute; a quiet one needs three.
//
// usage:  node scenarios/netdemolong.mjs [port] [--config level2|legacy|snap3]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline, readEngineLog, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ED = 14302, ROWS = 20;
// [MGOOOOOO] Tics recorded, and the packet's size over an ack's ten bytes, which is the answers it held.
export const RECORD_TICS = 35 * Number(process.env.ZX_DEMO_SECONDS || 70), ACKS_HELD = 65536 / 10;
export const DEMO = path.join(os.tmpdir(), "fuactl-netdemolong", `zxlong-${process.pid}`).split(path.sep).join("/");
// [MGOOOOOO] Each is pushed another way every tic, so no snapshot can leave its place out.
export const DECORATE = `ACTOR ZxRestless ${ED}
{
  Radius 8
  Height 16
  +NOGRAVITY
  +NOCLIP
  States
  {
  Spawn:
    PLSS A 1 ThrustThing(random(0, 255), 3, 1, 0)
    PLSS A 0 A_ScaleVelocity(0.6)
    Loop
  }
}
`;

export function buildRestlessPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 1024, angle: 0, type: 1 });
  for (let i = 0; i < ROWS * ROWS; i++) m.thing({ x: 256 + (i % ROWS) * 84, y: 256 + Math.floor(i / ROWS) * 84, height: 64, angle: 0, type: ED });
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([], []) })) }]);
}

export async function judgeNetplay(set, label) {
  fs.mkdirSync(path.dirname(DEMO), { recursive: true });
  const file = `${DEMO}.cld`, recorder = set.clients[0];
  const answer = (ok, says) => ({ lines: [`${ok ? "PASS" : "FAIL"} ${label}: ${says}`], failed: ok ? 0 : 1 });
  for (let tics = 0; tics < RECORD_TICS; tics += 350) await cap.waitTics(set.server.c, 350);
  await cap.exec(recorder.c, "quit").catch(() => {});
  recorder.c.close();
  recorder.c = null;
  for (const until = Date.now() + 15000; !fs.existsSync(file) && Date.now() < until; ) await cap.sleep(100);
  if (!fs.existsSync(file)) return answer(false, `the recorder wrote no demo at ${file}`);
  const size = fs.statSync(file).size, viewer = await addOffline(set, {});
  await cap.exec(viewer.c, `playdemo ${DEMO}`);
  await cap.waitInLevel(viewer.c);
  // [MGOOOOOO] The level's own clock, as skipped tics leave gametic where it was.
  const tic = async () => (await viewer.c.rpc("sim.tic")).leveltime, from = await tic();
  await viewer.c.rpc("console.exec", { text: `demo_skiptics ${RECORD_TICS - 105}` });
  let now = from;
  for (const until = Date.now() + 60000; now - from < RECORD_TICS - 105 && Date.now() < until; await cap.sleep(200)) now = await tic().catch(() => now);
  await cap.sleep(1000);
  const log = readEngineLog(viewer.inst), over = (log.match(/Overflow!/g) || []).length;
  try { fs.rmSync(file, { force: true }); } catch { /* ignore */ }
  if (now - from < RECORD_TICS - 105) return answer(false, `the playback came to tic ${now - from} of ${RECORD_TICS}`);
  return answer(over === 0, `${over} overflows in ${((now - from) / 35).toFixed(0)} seconds of a ${(size / 1048576).toFixed(1)} MB demo`);
}

const RECORDED = { players: 1, observers: 0, clientExtraArgs: [["-record", DEMO]] };
export const CONFIGS = [
  { name: "level2", ...RECORDED, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...RECORDED, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...RECORDED, serverCvars: { ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdemolong", wad: buildRestlessPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
