// [Doruk-Aksoy] What the atlas scenarios share: fua_dg_dynstats' atlas draws and misses read, and the verdict that a kind of piece drew from the atlas with the frame unchanged.
import os from "node:os";
import path from "node:path";
import { decodePNG, abDiff } from "../src/pngcore.mjs";
import { frozenAB } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] fua_dg_dynstats' draws from the atlas and its misses by reason ({ refused, model, shape, ... }), NaN draws where it prints none.
export function parseAtlasStats(text) {
  const t = String(text || "");
  const draws = /sprite atlas \w+: (\d+) draws from it/.exec(t);
  const missed = /\(missed: ([^)]*)\)/.exec(t);
  const misses = {};
  if (missed) for (const m of missed[1].matchAll(/(\d+) (\w+)/g)) misses[m[2]] = Number(m[1]);
  return { atlasDraws: draws ? Number(draws[1]) : NaN, misses };
}

// [Doruk-Aksoy] The verdict: `drawn` pieces of the kind `what` drew, `missed` of them stayed off the atlas (which must be none), something drew from it, and the atlas changed the frame no more than repeating it does.
export function judgeAtlasTaken(label, { what, drawn, missed, atlasDraws, changed, noise }) {
  if (!(drawn > 0)) return { line: `FAIL ${label}: no ${what} drew`, failed: 1 };
  if (!(atlasDraws > 0)) return { line: `FAIL ${label}: nothing drew from the atlas`, failed: 1 };
  if (missed !== 0) return { line: `FAIL ${label}: ${Number.isNaN(missed) ? "no count of" : missed} ${what} kept bindings of their own`, failed: 1 };
  if (!(changed <= Math.max(noise, 0.01))) return { line: `FAIL ${label}: the atlas changed the frame by ${changed.toFixed(4)} against a noise of ${noise.toFixed(4)}`, failed: 1 };
  return { line: `PASS ${label}: ${drawn} ${what} among ${atlasDraws} draws from the atlas, the frame ${changed.toFixed(4)} apart against ${noise.toFixed(4)} of noise`, failed: 0 };
}

// [Doruk-Aksoy] One launch judged from `at`: the atlas on, its stats read, `drawn(c, stats)` counting the kind's pieces and missKey naming its miss reason, then the frame with the atlas off, on and off.
export async function judgeAtlasLaunch(c, label, { at, tag, what, missKey, drawn }) {
  await cap.exec(c, "fua_dg_spriteatlas 1");
  await c.rpc("player.setpos", { ...at });
  await cap.waitTics(c, 35);
  const stats = parseAtlasStats(await cap.exec(c, "fua_dg_dynstats", { quietMs: 400 }));
  const count = await drawn(c, stats);
  const files = await frozenAB(c, { cvar: "fua_dg_spriteatlas", values: ["0", "1"], at, outDir: path.join(os.tmpdir(), `fuactl-${tag}`), tag: `${tag}_${label.replace(/\W+/g, "_")}` });
  if (files.some((f) => !f)) return { line: `FAIL ${label}: a capture came back empty`, failed: 1 };
  const [A, B, A2] = files.map((f) => decodePNG(f));
  const missed = missKey in stats.misses ? stats.misses[missKey] : NaN;
  return judgeAtlasTaken(label, { what, drawn: count, missed, atlasDraws: stats.atlasDraws, ...abDiff(A, B, A2, [0, 0.05, 1, 0.75]) });
}
