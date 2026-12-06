// [MGOOOOOO] APROP_FUA_HitSides and APROP_HitRadius set by a server script while debug explosions are on (features/hitshape): exit 0 when the server, its player's client
// [MGOOOOOO] and a late joiner all hold the pawn's 8 sides and 48-unit attack radius, which only that debug feed carries to clients, for the hitbox overlay.
//
// usage:  node scenarios/nethitsides.mjs
//         node src/cli.mjs scenarios nethitsides --side lan --cvar sv_debugexplosions=0     the feed off: both clients keep 4 sides and no radius, and it fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { buildNetApropPk3, netApropJudge } from "../src/netaprop.mjs";
import { APROP_FUA_HitSides } from "./hitsides.mjs";

// [MGOOOOOO] p_acs.h's APROP_HitRadius, a fixed-point override that reads 0 where none was set.
export const APROP_HitRadius = 50;
const FRACUNIT = 65536;

export const PROPS = [
  { key: "hitsides", aprop: APROP_FUA_HitSides, want: 8, what: "the hit shape's sides", shown: String },
  { key: "hitradius", aprop: APROP_HitRadius, want: 48 * FRACUNIT, what: "the attack radius", shown: (v) => String(v / FRACUNIT) },
];

export const buildNetHitSidesPk3 = () => buildNetApropPk3(PROPS);
export const judgeNetplay = netApropJudge(PROPS, "the server, the player's client and a late joiner hold the pawn's 8 sides and 48-unit attack radius");

// [MGOOOOOO] The legacy netcode, since snapshot level 3 sends no SetThingSize; every hosted server already runs with sv_cheats.
const DEBUG = { sv_debugexplosions: 1 };
export const CONFIGS = [{ name: "lan", players: 1, serverCvars: DEBUG }, { name: "ping100", players: 1, lag: "100", serverCvars: DEBUG }];

runScenarioIfMain(import.meta.url, () => ({ name: "nethitsides", wad: buildNetHitSidesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
