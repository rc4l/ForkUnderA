// [Doruk-Aksoy] APROP_MaxStepHeight and APROP_MaxDropOffHeight set by a server script (features/acs-parity): exit 0 when the server, its player's client and a late joiner all hold the new heights on the player's pawn.
//
// usage:  node scenarios/netacsstepheight.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import { buildNetApropPk3, netApropJudge, judgeHeld } from "../src/netaprop.mjs";

export const WANT = { step: 40 * 65536, drop: 100 * 65536 };
export const DEFAULT = 24 * 65536;
const units = (v) => v / 65536;
export const PROPS = [{ key: "step", aprop: 44, want: WANT.step, what: "a step height of", shown: units },
  { key: "drop", aprop: 45, want: WANT.drop, what: "a drop-off height of", shown: units }];

export const judgeHeights = (held) => judgeHeld(PROPS, held);
export const buildNetStepHeightPk3 = () => buildNetApropPk3(PROPS);
export const judgeNetplay = netApropJudge(PROPS, "the server, the player's client and a late joiner hold a step height of 40 and a drop-off height of 100");

// [Doruk-Aksoy] --side lan --cvar fua_debug_netdrop=65 leaves SetThingProperty unsent, and both clients keep the default 24.
export const CONFIGS = onSnapshots([{ name: "lan", players: 1 }, { name: "ping100", players: 1, lag: "100" }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netacsstepheight", wad: buildNetStepHeightPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
