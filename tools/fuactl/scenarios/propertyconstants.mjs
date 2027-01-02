// [Doruk-Aksoy] DECORATE integer properties given constant names (features/property-constants): exit 0 when an actor whose Stamina, Accuracy, Mass and Health are written with
// global, enum and inherited class constants, `|` and a parenthesized constant expression holds the values they make, and the flag line after them still applies.
//
// usage:  node scenarios/propertyconstants.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { actorDef } from "../src/decoratechecks.mjs";
import { sleep } from "../src/capture.mjs";

const NUM = 31600;
// [Doruk-Aksoy] Each property as written and the value it must hold.
export const PROPS = [
  { name: "Stamina", text: "ZX_PC_FIRE | ZX_PC_MAGIC | 1073741824", want: 1073741864 },
  { name: "Accuracy", text: "(3 << ZX_PC_SHIFT) | ZX_PC_OWN", want: 98307 },
  { name: "Mass", text: "ZX_PC_SPELL", want: 1024 },
  { name: "Health", text: "0x40|ZX_PC_MAGIC", want: 72 },
  // [Doruk-Aksoy] An empty string is 0, over the parent's 5.
  { name: "Threshold", text: '""', want: 0 },
];
export const PASS = "ZxPcPass", FAIL = "ZxPcFail";

export function propertyConstantsDecorate() {
  const consts = ["const int ZX_PC_FIRE = 32;", "const int ZX_PC_SHIFT = 15;", "enum { ZX_PC_MAGIC = 8, ZX_PC_SPELL = 1024 };"].join("\n") + "\n";
  // [Doruk-Aksoy] ZX_PC_OWN is the parent's own constant, and the -SOLID after the values must not be read as a subtraction.
  const base = "actor ZxPcBase\n{\n\tconst int ZX_PC_OWN = 3;\n\tThreshold 5\n\t+SOLID\n}\n";
  const test = PROPS.map((p) => `${p.name.toLowerCase()} == ${p.want}`).join(" && ");
  const check = actorDef(`ZxPcCheck : ZxPcBase`, [...PROPS.map((p) => `${p.name} ${p.text}`), "-SOLID", "+NOGRAVITY"],
    ["TNT1 A 2", 'TNT1 A 0 A_CheckFlag("SOLID", "Failed")', `TNT1 A 0 A_JumpIf(${test}, "Passed")`, "Goto Failed",
      "Passed:", `TNT1 A 0 A_SpawnItemEx("${PASS}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)`, "TNT1 A -1", "Stop",
      "Failed:", `TNT1 A 0 A_SpawnItemEx("${FAIL}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)`, "TNT1 A -1", "Stop"], NUM);
  const marker = (name) => actorDef(name, ["+NOGRAVITY", "+NOINTERACTION"]);
  return consts + base + check + marker(PASS) + marker(FAIL);
}

export function buildPropertyConstantsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  m.thing({ x: 320, y: 128, angle: 0, type: NUM });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: propertyConstantsDecorate() }]);
}

// [Doruk-Aksoy] The verdict from the classes of the map's actors: one pass marker and no fail marker.
export function judgePropertyConstantsFrom(label, classes) {
  const passes = classes.filter((c) => c === PASS).length, fails = classes.filter((c) => c === FAIL).length;
  const ok = passes === 1 && fails === 0;
  const said = ok ? `${PROPS.map((p) => `${p.name} ${p.want}`).join(", ")} from their constants`
    : (passes + fails === 0 ? "the check actor reached no verdict (did DECORATE load?)" : `${passes} passed and ${fails} failed, where one pass is wanted`);
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${said}`, failed: ok ? 0 : 1 };
}


export async function judgePropertyConstants(c, inst, label) {
  await sleep(500);
  const actors = (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
  return judgePropertyConstantsFrom(label, actors.map((a) => a.c));
}

runScenarioIfMain(import.meta.url, () => ({ name: "propertyconstants", wad: buildPropertyConstantsWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgePropertyConstants }), compareEachLaunch);
