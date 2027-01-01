// [Doruk-Aksoy] A room littered with 20,000 short-lived actors, then a garbage collection: exit 0 when it is spread over many tics, none doing more than a small share of it, where one or two did it all and the game stood still.
//
// usage:  node scenarios/gcpace.mjs [port]
import fs from "node:fs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
export const COUNTER = "gc/tic_work";
export const PER_TIC = 150, LITTER_TICS = 140;
// [Doruk-Aksoy] The fewest frames a collection's work may fall in, where the old pace took two, and the largest share of it one may do.
export const LIMITS = { frames: 10, share: 0.15 };

export const DECORATE = `actor ZxGcScrap
{
  +NOINTERACTION
  states
  {
  Spawn:
    TNT1 A 3
    stop
  }
}
actor ZxGcLitter
{
  +NOINTERACTION
  states
  {
  Spawn:
${`    TNT1 ${"A".repeat(PER_TIC)} 0 A_SpawnItemEx("ZxGcScrap", random(-64, 64), random(-64, 64), 32)\n    TNT1 A 1\n`.repeat(LITTER_TICS)}    stop
  }
}
`;

export function buildGcPaceWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: Buffer.from(DECORATE) }]);
}

// [Doruk-Aksoy] The work each frame of a fua_capture CSV did, those that did some, or null without the counter.
export function workOf(csv) {
  const [head, ...rows] = csv.trim().split(/\r?\n/).map((l) => l.split(","));
  const at = head.indexOf(COUNTER);
  return at < 0 ? null : rows.map((r) => Number(r[at]) || 0).filter((n) => n > 0);
}

// [Doruk-Aksoy] The faults in the work the frames of one collection did.
export function judgeWork(work) {
  if (!work) return [`no counter ${COUNTER}, so the collector keeps no pace`];
  if (work.length < LIMITS.frames) return [`the collection took ${work.length} frames, under ${LIMITS.frames}`];
  const share = Math.max(...work) / work.reduce((a, b) => a + b, 0);
  return share > LIMITS.share ? [`one frame did ${(share * 100).toFixed(0)}% of the collection, over ${LIMITS.share * 100}%`] : [];
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "summon ZxGcLitter");
  await cap.waitTics(c, LITTER_TICS + 20);
  await cap.exec(c, `fua_capture start ${label.replace(/\W+/g, "-")}-gcpace`, { quietMs: 300 });
  await cap.exec(c, "gc now");
  await cap.waitTics(c, 245);
  const stopped = await cap.exec(c, "fua_capture stop", { quietMs: 800, maxMs: 60000 });
  const file = /wrote (\S+\.csv)/.exec(stopped)?.[1];
  const work = file ? workOf(fs.readFileSync(file, "utf8")) : null, faults = judgeWork(work);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: one collection over ${work.length} frames`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "gcpace", wad: buildGcPaceWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
