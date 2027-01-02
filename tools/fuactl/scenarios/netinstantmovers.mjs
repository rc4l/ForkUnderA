// [Doruk-Aksoy] instantmovers' ceiling and floor that jump in one tic, run by a server whose movers ride snapshot records (fua_snap_nolegacy 3): exit 0 when no frame of a client's, on loopback or at 100 ms, draws either between its two ends.
// [MGOOOOOO] And by one whose movers go by commands, as at level 2.
//
// usage:  node scenarios/netinstantmovers.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addPlayerStarts } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { buildInstantMoversWad, watchJumps, START_SCRIPT, VANTAGE } from "./instantmovers.mjs";

export const CONFIGS = [{ name: "legacy", players: 1, serverCvars: LEGACY_SERVER_CVARS },
  ...[{ name: "lan", players: 1 }, { name: "ping100", players: 1, lag: "100" }].map((c) => ({ ...c, serverCvars: { fua_snap_nolegacy: 3 } }))];

export async function judgeNetplay(set, label) {
  const [player] = set.clients;
  await cap.exec(set.server.c, `puke ${START_SCRIPT}`, { quietMs: 100 });
  await cap.waitTics(set.server.c, 70);
  return watchJumps(player.c, label, "netinstantmovers-");
}

runScenarioIfMain(import.meta.url, () => ({ name: "netinstantmovers", wad: buildInstantMoversWad((m) => addPlayerStarts(m, [[VANTAGE.x, VANTAGE.y]])), maps: ["MAP01", "MAP02"], configs: CONFIGS, judgeNetplay }), compareNetplay);
