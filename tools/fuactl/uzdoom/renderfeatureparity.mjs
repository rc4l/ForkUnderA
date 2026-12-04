// [Doruk-Aksoy] RenderRequired/RenderHidden parity with UZDoom's hardware renderers: a block requiring features they have draws (magenta), one requiring
// [Doruk-Aksoy] COLORMAP or hiding from TRUECOLOR does not (both cyan, one only inheriting), and one hiding from COLORMAP draws (blue).
// usage: node uzdoom/renderfeatureparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runBlockParity } from "./blocks.mjs";

// [Doruk-Aksoy] UZDoom's DECORATE knows no RFF_ names (constants.zs is ZScript's), so the features go as numbers: POLYGONAL 1024, TRUECOLOR 2048, COLORMAP 512.

export const BLOCKS = [
  { cls: "ZxNeedsPoly", num: 20341, colour: "M", ahead: 300, x: 380, drawn: true, props: ["RenderRequired 3072"] },
  { cls: "ZxNeedsColormap", num: 20342, colour: "C", ahead: 300, x: 470, drawn: false, props: ["RenderRequired 512"] },
  { cls: "ZxNeedsColormapToo", parent: "ZxNeedsColormap", num: 20343, colour: "C", ahead: 300, x: 560, drawn: false },
  { cls: "ZxHidesFromTrue", num: 20344, colour: "C", ahead: 300, x: 650, drawn: false, props: ["RenderHidden 2048"] },
  { cls: "ZxHidesFromColormap", num: 20345, colour: "B", ahead: 600, x: 512, drawn: true, props: ["RenderHidden 512"] },
];

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url))
  process.exit(await runBlockParity({ name: "renderfeature", what: "RenderRequired and RenderHidden against the renderer's features", blocks: BLOCKS,
    args: process.argv.slice(2) }));
