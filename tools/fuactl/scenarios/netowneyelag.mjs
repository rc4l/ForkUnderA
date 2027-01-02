// [Doruk-Aksoy] owneyelag on a client at snapshot level 3, on a LAN and at 100 ms: exit 0 when its own motion trails its aim no more with tics on the game thread than inline, and what it carries stays by it.
//
// usage:  node scenarios/netowneyelag.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { buildOwnEyePk3, judgeRuns } from "./owneyelag.mjs";

const AT3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "level3-lan", players: 1, serverCvars: AT3 },
  { name: "level3-ping100", players: 1, lag: "100", serverCvars: AT3 },
  // [Doruk-Aksoy] What the player carries run by the server, as most mods have it, so the client draws mirrors of it.
  { name: "level3-lan-mirrored", players: 1, serverCvars: AT3, mirrored: true, wad: buildOwnEyePk3({ clientside: false }) },
  { name: "level3-ping100-mirrored", players: 1, lag: "100", serverCvars: AT3, mirrored: true, wad: buildOwnEyePk3({ clientside: false }) },
];

export const judgeNetplay = (set, label, { config } = {}) =>
  judgeRuns(set.clients[0].c, label, { early: process.env.OWNEYE_EARLY ?? null, tag: config?.name ?? "net", mirrored: !!config?.mirrored });

runScenarioIfMain(import.meta.url, () => ({ name: "netowneyelag", wad: buildOwnEyePk3(), maps: ["MAP01"], configs: CONFIGS.filter((c) => !process.env.OWNEYE_PLACE || c.name.includes(process.env.OWNEYE_PLACE)), judgeNetplay }), compareNetplay);
