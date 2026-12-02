// [Doruk-Aksoy] APROP_FUA_ThruBits set by a server script (features/thru-bits): exit 0 when the server, its player's client and a late joiner all hold the new groups on the
// [Doruk-Aksoy] player's pawn, which the client's own collisions read when it predicts the pawn's moves; groups 1 and 32 both arrive.
//
// usage:  node scenarios/netthrubits.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import { buildNetApropPk3, netApropJudge } from "../src/netaprop.mjs";
import { APROP_FUA_ThruBits } from "./thrubits.mjs";

export const WANT = -2147483647;
export const PROPS = [{ key: "thrubits", aprop: APROP_FUA_ThruBits, want: WANT, what: "the groups", shown: (v) => `0x${(v >>> 0).toString(16)}` }];

export const buildNetThruBitsPk3 = () => buildNetApropPk3(PROPS);
export const judgeNetplay = netApropJudge(PROPS, "the server, the player's client and a late joiner hold the pawn's groups 1 and 32");

// [Doruk-Aksoy] --side lan --cvar fua_debug_netdrop=65 leaves SetThingProperty unsent, and both clients keep no groups.
export const CONFIGS = onSnapshots([{ name: "lan", players: 1 }, { name: "ping100", players: 1, lag: "100" }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netthrubits", wad: buildNetThruBitsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
