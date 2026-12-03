// [Doruk-Aksoy] Particles in a height transfer's sector, Vulkan standalone held to GL by the sprite check: exit 0 when the fountain's particles are drawn and none differs from
// GL's, as a particle queued with the walk's fake flat once read it after that flat died (DnD on Eviternity II's Boreas crashed in DeriveParticle; a later flat's light showed first).
//
// usage:  node scenarios/particlefakeflat.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";

const RED_PARTICLE_FOUNTAIN = 9027;

// [Doruk-Aksoy] Two lakes under height transfers, each lit its own way: the near one holds the fountain, and the far one, walked after it, reuses the stack slot the near one's fake flat had.
export const LAKES = [
  { tag: 5, box: [256, 256, 768, 512], lightlevel: 96, lightcolor: 0xff4040 },
  { tag: 6, box: [256, 640, 768, 896], lightlevel: 240, lightcolor: 0x40ff40 },
];

export function buildParticleFakeFlatWad() {
  const m = new UdmfMap();
  const shore = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  LAKES.forEach((lake, i) => {
    const [x1, y1, x2, y2] = lake.box;
    m.block(x1, y1, x2, y2, { heightfloor: -128, heightceiling: 256, texturefloor: "FWATER1", textureceiling: "CEIL3_5", lightlevel: lake.lightlevel,
      lightcolor: lake.lightcolor, id: lake.tag }, shore, () => ({}), () => ({ texturebottom: "BROWN1" }));
    // [Doruk-Aksoy] Each lake's control sector, sealed away, its floor the surface.
    m.room(3000 + 400 * i, 3000, 3128 + 400 * i, 3128, { heightfloor: -32, heightceiling: 512, texturefloor: "FLAT5_3", textureceiling: "FWATER1", lightlevel: 160 },
      (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: edge === "west" ? { special: SPECIAL.Transfer_Heights, arg0: lake.tag } : {} }));
  });
  m.thing({ x: 512, y: 384, angle: 90, type: RED_PARTICLE_FOUNTAIN });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] From the shore, both lakes ahead, the near one with the fountain walked first.
export const VANTAGES = [{ name: "shore", at: { x: 512, y: 128, z: 0, angle: 90, pitch: 15 } }];

// [Doruk-Aksoy] The fountain's particles drawn, then every sprite and particle held to GL's since the launch.
export const COUNTER = [
  { command: "fua_particles", label: "particles drawn", pattern: "particles: (\\d+) drawn", floor: 1 },
  { command: "fua_sprite_report", label: "sprites and particles that differed from GL's", pattern: "(\\d+) differed", ceiling: 0 },
];

export const SIDES = [{ name: "standalone", glBeside: true, cvars: { fua_dg_standalone: 1, fua_sprite_check: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "particlefakeflat", wad: buildParticleFakeFlatWad(), maps: ["MAP01"],
  vantages: VANTAGES, counter: COUNTER, sides: SIDES, holdTics: 70 }), compareCounter);
