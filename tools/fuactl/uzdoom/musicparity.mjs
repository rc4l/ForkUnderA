// [Doruk-Aksoy] MIDI parity with UZDoom: the same song rendered by writewave on each ZMusic synth that plays from what both engines ship, with the same settings, must give the same samples.
// usage: node uzdoom/musicparity.mjs [--port 7874]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { songMidi } from "../scenarios/mididefault.mjs";

const ROOT = fileURLToPath(new URL("../../../", import.meta.url));
// [Doruk-Aksoy] writewave hands the synth's name to it as a soundfont name, which falls back to the first soundfont found, so UZDoom searches only the folder ours finds first.
export const SOUNDFONT_INI = `[SoundfontSearch.Directories]\nPath=${path.join(ROOT, "tools/soundfonts").replace(/\\/g, "/")}\n`;
export const RATE = 44100;

// [Doruk-Aksoy] Each synth by writewave's name for it, and the lump its song is in, since writewave names its wave after the song.
export const SYNTHS = [
  { synth: "OPL", lump: "zxopl" },
  { synth: "ADL", lump: "zxadl" },
  { synth: "OPN", lump: "zxopn" },
  { synth: "Timidity++", lump: "zxtim" },
  { synth: "FluidSynth", lump: "zxfluid" },
];

// [Doruk-Aksoy] Settings whose defaults differ between the engines, pinned to the same value on both.
export const PINS = { opl_core: 3, fluid_reverb: 0, fluid_chorus: 0 };

export function buildMusicParityPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  const song = songMidi();
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, ...SYNTHS.map((s) => ({ name: `music/${s.lump}.mid`, data: song }))]);
}

// [Doruk-Aksoy] The console command that renders one synth's song.
export const writeCommand = (s) => `writewave ${s.lump} 0 ${RATE} ${s.synth}`;

// [Doruk-Aksoy] A WAV's sample bytes (its data chunk), or null for no WAV.
export function waveData(bytes) {
  if (!bytes || bytes.length < 12 || bytes.toString("latin1", 0, 4) !== "RIFF" || bytes.toString("latin1", 8, 12) !== "WAVE") return null;
  for (let at = 12; at + 8 <= bytes.length;) {
    const id = bytes.toString("latin1", at, at + 4), size = bytes.readUInt32LE(at + 4);
    if (id === "data") return bytes.subarray(at + 8, Math.min(bytes.length, at + 8 + size));
    at += 8 + size + (size & 1);
  }
  return null;
}

// [Doruk-Aksoy] How one synth's two renders compare: "same", or what differs.
export function compareWaves(ours, theirs) {
  const a = waveData(ours), b = waveData(theirs);
  if (!a) return ours ? "ours is no WAV" : "ours wrote nothing";
  if (!b) return theirs ? "UZDoom's is no WAV" : "UZDoom wrote nothing";
  if (a.length !== b.length) return `ours has ${a.length} sample bytes, UZDoom's ${b.length}`;
  let differ = 0;
  for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) differ++;
  return differ ? `${differ} of ${a.length} sample bytes differ` : "same";
}

async function main(args) {
  const { withOurs } = await import("./shots.mjs");
  const { runUzdoomIn } = await import("../src/uzdoom.mjs");
  const { BridgeClient } = await import("../src/client.mjs");
  const { resolveEngine } = await import("../src/launch.mjs");
  const cap = await import("../src/capture.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "musicparity-"));
  const file = path.join(out, "musicparity.pk3");
  fs.writeFileSync(file, buildMusicParityPk3());

  const uz = runUzdoomIn({ pk3: file, map: "MAP01", dir: path.join(out, "uzdoom"), chain: `${SYNTHS.map(writeCommand).join(";")};wait 5;quit`,
    extra: Object.entries(PINS).flatMap(([k, v]) => [`+${k}`, v]), ini: SOUNDFONT_INI, tries: 1, timeoutMs: 120000 });
  // [Doruk-Aksoy] Our engine runs in its binary's folder, so each wave is moved from there into the run's.
  const ours = path.join(out, "ours");
  fs.mkdirSync(ours);
  await withOurs(file, "MAP01", { port }, async ({ token }) => {
    const c = await new BridgeClient().connect(port, { token });
    try {
      for (const [k, v] of Object.entries(PINS)) await cap.exec(c, `${k} "${v}"`);
      for (const s of SYNTHS) await cap.exec(c, writeCommand(s), { until: /Successfully wrote|failed|Unable|Unknown/, maxMs: 60000 });
    } finally { c.close(); }
  });
  for (const s of SYNTHS) {
    const wrote = path.join(path.dirname(resolveEngine()), s.lump);
    if (fs.existsSync(wrote)) fs.renameSync(wrote, path.join(ours, s.lump));
  }

  let failed = 0;
  console.log(`MIDI rendered by writewave at ${RATE} Hz on each synth, ours against UZDoom`);
  for (const s of SYNTHS) {
    const read = (dir) => (dir && fs.existsSync(path.join(dir, s.lump)) ? fs.readFileSync(path.join(dir, s.lump)) : null);
    const verdict = compareWaves(read(ours), read(uz.dir));
    failed += verdict === "same" ? 0 : 1;
    console.log(`  ${s.synth.padEnd(11)} ${verdict === "same" ? "ok" : `MISMATCH: ${verdict}`}`);
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} mismatch(es); UZDoom's in ${uz.dir}, ours in ${ours}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
