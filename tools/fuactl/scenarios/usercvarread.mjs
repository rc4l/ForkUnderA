// [Doruk-Aksoy] GetCVar of a user cvar offline from an actor with no player, as a mod's effect asks for its player's own setting: exit 0 when ACS and DECORATE both read the local player's value, where UZDoom and the old build read 0.
//
// usage:  node scenarios/usercvarread.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, addToCVar, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";

// [Doruk-Aksoy] The scripts' strings: the user cvar the launch sets and the counter each read that sees it adds to.
export const STRINGS = ["zx_ucv_mine", "zx_ucv_seen"];
const MINE = 0, SEEN = 1;
// [Doruk-Aksoy] The value the launch gives the user cvar, which its default 0 never is.
export const MINE_VALUE = 5;
// [Doruk-Aksoy] The bit each read adds when it sees the value, and the one the actor's script adds on running at all, so 7 is both reads right.
export const BITS = { acs: 1, decorate: 2, ran: 4 };
const NUM = 20540;

// [Doruk-Aksoy] Script 1, which the actor runs: the bit that says it ran, then ACS's own read; script 2, which the actor's DECORATE read jumps to.
export function buildScripts() {
  const read = new AcsScript();
  read.emit(...addToCVar(SEEN, BITS.ran), PCD.PUSHNUMBER, MINE, PCD.GETCVAR, PCD.PUSHNUMBER, MINE_VALUE, PCD.EQ).jump(PCD.IFNOTGOTO, "done");
  read.emit(...addToCVar(SEEN, BITS.acs));
  read.label("done").emit(PCD.TERMINATE);
  return acsScripts([
    { number: 1, type: SCRIPT.CLOSED, code: read.words() },
    { number: 2, type: SCRIPT.CLOSED, code: [...addToCVar(SEEN, BITS.decorate), PCD.TERMINATE] },
  ], STRINGS);
}

// [Doruk-Aksoy] A plain actor, never a player, that runs script 1 and reads the user cvar in DECORATE.
export const DECORATE = `actor ZxUserCVarReader ${NUM}
{
\t+NOINTERACTION
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 1 ACS_ExecuteAlways(1, 0)
\t\tTNT1 A 1 A_JumpIf(GetCVar("${STRINGS[MINE]}") == ${MINE_VALUE}, "Seen")
\t\tTNT1 A -1
\t\tStop
\tSeen:
\t\tTNT1 A 1 ACS_ExecuteAlways(2, 0)
\t\tTNT1 A -1
\t\tStop
\t}
}
`;

export function buildUserCVarReadPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.thing({ x: 256, y: 384, angle: 0, type: NUM });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: buildScripts() })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "cvarinfo.txt", data: `user int ${STRINGS[MINE]} = 0;\nserver int ${STRINGS[SEEN]} = 0;\n` },
  ]);
}

export const VANTAGES = [{ name: "room", at: { x: 256, y: 128, z: 0, angle: 90, pitch: 0 } }];

export const COUNTER = { command: STRINGS[SEEN], label: "reads that saw the player's value (ACS 1, DECORATE 2, ran 4)",
  pattern: `"${STRINGS[SEEN]}" is "(\\d+)"`, floor: BITS.acs + BITS.decorate + BITS.ran };

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, [STRINGS[MINE]]: MINE_VALUE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "usercvarread", wad: buildUserCVarReadPk3(), maps: ["MAP01"],
  vantages: VANTAGES, counter: COUNTER, sides: SIDES }), compareCounter);
