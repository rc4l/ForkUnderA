// [Kaori-Chani] A client slot's snapshot tables: exit 0 when refused connects take none, a join takes one slot's and a leave gives them back, and a client that rejoins, cleanly or over its own slot, sees the server's world.
//
// usage:  node scenarios/netslotmemory.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, addClient, connectRefused, joinFromConsole, joinGame, readEngineLog } from "../src/netplay.mjs";
import { clientAgreement } from "../src/netdiff.mjs";
import { stopInstance } from "../src/launch.mjs";
import * as cap from "../src/capture.mjs";
import { scaled } from "../src/timeouts.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const PASSWORD = "slotmemory";
// [Kaori-Chani] How many connects are refused before the count is read last.
export const TRIES = 4;

// [Kaori-Chani] A room of barrels and items, so a client that joined on a stale reference would miss some.
export function buildSlotMemoryWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256]]) m.thing({ x, y: 64, angle: 90, type });
  for (let i = 0; i < 24; i++) m.thing({ x: 96 + (i % 8) * 112, y: 400 + Math.floor(i / 8) * 160, angle: 0, type: i % 2 ? 2035 : 2014 });
  return wad(mapLumps("MAP01", m));
}

// [Kaori-Chani] The slot counts a server's `[snap]` reports gave, oldest first.
export function slotCounts(logText) {
  return [...String(logText ?? "").matchAll(/client tables: (\d+) slots/g)].map((m) => Number(m[1]));
}

// [Kaori-Chani] Each step whose count is not the one it should be, as { step, held, want }.
export function judgeSlots(readings) {
  return readings.filter((r) => r.held !== r.want)
    .map((r) => `${r.step}: ${r.held === null ? "the server reported no count" : `${r.held} slots hold tables`}, not ${r.want}`);
}

// [Kaori-Chani] The count of a report made after the call: the second new one, since the first may have been queued before it.
async function slotsHeld(set) {
  const before = slotCounts(readEngineLog(set.server.inst)).length;
  await cap.exec(set.server.c, "fua_snap_stats 1", { quietMs: 100 });
  const deadline = Date.now() + scaled(15000);
  while (Date.now() < deadline) {
    const counts = slotCounts(readEngineLog(set.server.inst));
    if (counts.length >= before + 2) return counts[before + 1];
    await cap.sleep(200);
  }
  return null;
}

// [Kaori-Chani] The server's own count of its clients, down to n once a leave has reached it.
async function waitClients(set, n) {
  const deadline = Date.now() + scaled(15000);
  while (((await set.server.c.rpc("net.state", {}))?.clients || []).length > n && Date.now() < deadline) await cap.sleep(200);
}

async function judgeRefused(set, readings, faults) {
  readings.push({ step: "before any connect", held: await slotsHeld(set), want: 0 });
  const refused = await connectRefused(set, "Incorrect password.", { tries: TRIES, cvars: { ...set.clientCvars, cl_password: "wrongone" } });
  if (refused < TRIES) faults.push(`${refused} of ${TRIES} connects were refused for their password`);
  readings.push({ step: `after ${TRIES} refused connects`, held: await slotsHeld(set), want: 0 });
  return 0;
}

async function agree(set, client, label, lines) {
  const r = await clientAgreement(set.server.c, [client], label);
  lines.push(...r.lines);
  return r.failed;
}

async function judgeRejoin(set, readings, faults, label, lines) {
  const [client] = set.clients;
  readings.push({ step: "after the join", held: await slotsHeld(set), want: 1 });
  await cap.exec(client.c, "disconnect");
  await waitClients(set, 0);
  readings.push({ step: "after the leave", held: await slotsHeld(set), want: 0 });
  await joinFromConsole(client.c, `127.0.0.1:${set.gamePort}`);
  await cap.waitInLevel(client.c, scaled(60000));
  if (!(await joinGame(client, set.server.c)).joined) { faults.push("the client never joined again"); return 0; }
  readings.push({ step: "after the second join", held: await slotsHeld(set), want: 1 });
  return agree(set, client, label, lines);
}

// [Kaori-Chani] A client killed and started again on the same port, which the server takes as its slot connecting anew.
async function judgeUnclean(set, readings, faults, label, lines) {
  const args = ["-port", String(set.gamePort + 500)];
  const first = await addClient(set, { args });
  first.c.close();
  await stopInstance(first.inst);
  set.clients.pop();
  if (!((await set.server.c.rpc("net.state", {}))?.clients || []).length) faults.push("the killed client's slot was already let go");
  const again = await addClient(set, { args });
  if (again.player !== first.player) faults.push(`the client came back as player ${again.player}, not over its slot ${first.player}`);
  readings.push({ step: "after the reconnect", held: await slotsHeld(set), want: 1 });
  return agree(set, again, label, lines);
}

const JUDGES = { refused: judgeRefused, rejoin: judgeRejoin, unclean: judgeUnclean };

export async function judgeNetplay(set, label, { config }) {
  const readings = [], faults = [], lines = [];
  const failed = await JUDGES[config.name](set, readings, faults, label, lines);
  await cap.exec(set.server.c, "fua_snap_stats 0", { quietMs: 100 });
  faults.push(...judgeSlots(readings));
  const read = readings.map((r) => `${r.step} ${r.held}`).join(", ");
  lines.push(faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: slots holding tables ${read}`);
  return { lines, failed: failed + (faults.length ? 1 : 0) };
}

export const CONFIGS = [
  { name: "refused", players: 0, serverCvars: { ...SNAP_SERVER_CVARS, sv_password: PASSWORD, sv_forcepassword: 1 } },
  { name: "rejoin", players: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "unclean", players: 0, serverCvars: SNAP_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netslotmemory", wad: buildSlotMemoryWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
