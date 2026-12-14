// [Doruk-Aksoy] A client whose every frame takes about 150 ms: exit 0 when its game still advances as fast as the server's, since a client takes the net layer's input backlog, not the threaded loop's three tics.
//
// usage:  node scenarios/netslowclient.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { buildWadDownloadWad } from "./waddownload.mjs";
import * as cap from "../src/capture.mjs";

export const STALL_US = 150000, RUN_MS = 11000;
// [Doruk-Aksoy] The least share of the server's tics the slow client's game must run over the same time; about 0.58 when it held three tics of input.
export const MIN_SHARE = 0.9;

// [Doruk-Aksoy] The verdict from how many tics the server and the slow client each ran over the same wall time, and whether the client was still playing.
export function judgeAdvance(label, { serverTics, clientTics, playing }) {
  const faults = [];
  if (serverTics <= 0) faults.push("the server ran no tics");
  const share = serverTics > 0 ? clientTics / serverTics : 0;
  if (serverTics > 0 && share < MIN_SHARE)
    faults.push(`the client ran ${clientTics} tics to the server's ${serverTics} (${share.toFixed(2)}), its game slowed by its ${STALL_US / 1000} ms frames`);
  if (!playing) faults.push("the client left the game");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the client ran ${clientTics} tics to the server's ${serverTics} through ${STALL_US / 1000} ms frames`, failed: 0 };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const [client] = set.clients;
  await client.c.rpc("console.exec", { text: `fua_debug_framestall_us ${STALL_US}` });
  // [Doruk-Aksoy] A second for the stall to take hold before the count starts.
  await cap.sleep(1000);
  const tic = async (c) => cap.ticOf(await c.rpc("sim.tic", {}));
  const s0 = await tic(sc), c0 = await tic(client.c);
  await cap.sleep(RUN_MS);
  const s1 = await tic(sc), c1 = await tic(client.c);
  await client.c.rpc("console.exec", { text: "fua_debug_framestall_us 0" });
  const row = ((await sc.rpc("net.state", {}))?.clients || []).find((c) => c.player === client.player);
  return judgeAdvance(label, { serverTics: s1 - s0, clientTics: c1 - c0, playing: !!row && row.state === "spawned" });
}

// [Doruk-Aksoy] One client on loopback, on the legacy netcode and on snapshots.
export const CONFIGS = [{ name: "slow", players: 1 },
  { name: "slowsnap", players: 1, serverCvars: { fua_snap: 1, fua_snap_send: 1, fua_snap_nolegacy: 2 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netslowclient", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
