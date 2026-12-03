// [rc4l] A DeHackEd patch's startup log: exit 0 when an MBF codepointer alias (RandomJump) still runs as A_Jump and prints nothing, as in UZDoom, where it printed one line per frame and Eviternity II's patch 525.
//
// usage:  node scenarios/dehlog.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

// [rc4l] Two DEHEXTRA things: the jumper's spawn frame jumps by the alias to a frame that removes it, the stayer's loops.
export const JUMPER = { cls: "Deh_Actor_150", ednum: 30150 };
export const STAYER = { cls: "Deh_Actor_151", ednum: 30151 };

export const DEHACKED = `Patch File for DeHackEd v3.0
Doom version = 2021
Patch format = 6

Thing 151 (Zx Jumper)
ID # = ${JUMPER.ednum}
Initial frame = 1100
Bits = 0

Thing 152 (Zx Stayer)
ID # = ${STAYER.ednum}
Initial frame = 1102
Bits = 0

Frame 1100
Sprite number = 0
Sprite subnumber = 0
Duration = 1
Next frame = 1100
Unknown 1 = 1101
Unknown 2 = 256

Frame 1101
Sprite number = 0
Sprite subnumber = 0
Duration = 1
Next frame = 0

Frame 1102
Sprite number = 0
Sprite subnumber = 0
Duration = 1
Next frame = 1102

[CODEPTR]
FRAME 1100 = RandomJump
`;

export function buildWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  m.thing({ x: 256, y: 64, angle: 0, type: JUMPER.ednum });
  m.thing({ x: 256, y: 192, angle: 0, type: STAYER.ednum });
  return wad([...mapLumps("MAP01", m), { name: "DEHACKED", data: DEHACKED }]);
}

// [rc4l] The faults in a launch's log and actors: an alias line printed, the jumper still there, or the stayer gone.
export function judge(label, log, actors) {
  const has = (cls) => actors.some((a) => a.c === cls);
  const faults = [];
  const alias = String(log).split(/\r?\n/).filter((l) => l.includes(" --> "));
  if (alias.length) faults.push(`the log has ${alias.length} alias line(s), first "${alias[0].trim()}"`);
  if (has(JUMPER.cls)) faults.push("the RandomJump thing never jumped");
  if (!has(STAYER.cls)) faults.push("the looping thing is gone too");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: RandomJump ran as A_Jump and the log printed no alias`, failed: 0 };
}

export function compareCases(opts) {
  return compareEachLaunch({ ...opts, name: "dehlog", wad: buildWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch: async (c, inst, label) => {
    await cap.waitTics(c, 35);
    const actors = (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
    return judge(label, readEngineLog(inst), actors);
  } });
}

runScenarioIfMain(import.meta.url, () => ({ name: "dehlog", maps: ["MAP01"] }), compareCases);
