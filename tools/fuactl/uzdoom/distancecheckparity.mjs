// [Doruk-Aksoy] DistanceCheck parity with UZDoom: a CVARINFO int of 512 is the farthest three blocks draw at, a near magenta one, a far cyan one that only inherits
// [Doruk-Aksoy] the check, and a far blue one without it; both engines must draw magenta and blue and never cyan.
// usage: node uzdoom/distancecheckparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runBlockParity } from "./blocks.mjs";

export const CVARINFO = "user int zx_drawfar = 512;\n";

export const BLOCKS = [
  { cls: "ZxNearBlock", num: 20331, colour: "M", ahead: 300, x: 400, drawn: true, props: ['DistanceCheck "zx_drawfar"'] },
  { cls: "ZxFarBlock", parent: "ZxNearBlock", num: 20332, colour: "C", ahead: 700, x: 560, drawn: false },
  { cls: "ZxPlainBlock", num: 20333, colour: "B", ahead: 700, x: 680, drawn: true },
];
export const EXTRA = [{ name: "cvarinfo.txt", data: CVARINFO }];

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url))
  process.exit(await runBlockParity({ name: "distancecheck", what: "DistanceCheck hides an actor past its CVar's distance, inherited too", blocks: BLOCKS, extra: EXTRA,
    args: process.argv.slice(2) }));
