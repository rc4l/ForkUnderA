// [Doruk-Aksoy] A_CopySpriteFrame parity with UZDoom: a TNT1 block copying a hidden source's cyan sprite draws, one refused the sprite with CPSF_NOSPRITE
// [Doruk-Aksoy] stays unseen (yellow), and a plain magenta block shows the picture works.
// usage: node uzdoom/copyspriteframeparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runBlockParity } from "./blocks.mjs";

// [Doruk-Aksoy] A source no renderer draws, holding a block colour's sprite for another to copy.
export const sourceDef = (cls, colour) => [`actor ${cls}`, "{", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tRenderStyle None", "\tStates", "\t{", "\tSpawn:",
  `\t\tZXB${colour} A -1`, "\t\tStop", "\t}", "}", ""].join("\n");
// [Doruk-Aksoy] A block that spawns its source as its target a tic in (a first state's action never runs), then copies from it in a state held for good.
const copier = (source, flags = "") => ["TNT1 A 1", `TNT1 A 0 A_SpawnItemEx("${source}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION|SXF_ISTARGET)`,
  `TNT1 A -1 A_CopySpriteFrame(AAPTR_TARGET, AAPTR_DEFAULT${flags})`, "Stop"];

export const BLOCKS = [
  { cls: "ZxCopyDest", num: 20351, colour: "C", ahead: 300, x: 420, drawn: true, defs: sourceDef("ZxCopySrcC", "C"), states: copier("ZxCopySrcC") },
  { cls: "ZxCopyNoSprite", num: 20352, colour: "Y", ahead: 300, x: 520, drawn: false, defs: sourceDef("ZxCopySrcY", "Y"), states: copier("ZxCopySrcY", ", CPSF_NOSPRITE") },
  { cls: "ZxCopyControl", num: 20353, colour: "M", ahead: 300, x: 620, drawn: true },
];

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url))
  process.exit(await runBlockParity({ name: "copyspriteframe", what: "A_CopySpriteFrame's sprite copied or refused", blocks: BLOCKS, args: process.argv.slice(2) }));
