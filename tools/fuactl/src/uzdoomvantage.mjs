// [Doruk-Aksoy] UZDoom as a template scenario's reference side: one hidden UZDoom run per map stands its player at each vantage, as player.setpos stands ours, and screenshots it,
// the frames kept by what made them so an unchanged scenario never runs UZDoom twice.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import crypto from "node:crypto";
import { wad } from "./udmf.mjs";
import { runUzdoomBesideIn, uzdoomExe, uzdoomEntered, matchedCvars, UZDOOM_SWITCHES } from "./uzdoom.mjs";
import { decodePNG, isBlankImage, pngSize } from "./pngcore.mjs";

// [Doruk-Aksoy] The setting the chain sets to a vantage's index for UZDoom's handler to stand the player there, read each tic, as a netevent lands one or two tics later by how far the net code ran ahead.
export const VANTAGE_EVENT = "fua_at";
// [Doruk-Aksoy] The tics between standing at a vantage and its picture, on UZDoom's side from the tic its handler logs and as template.mjs's grab waits on ours.
export const HOLD_TICS = 15;
// [Doruk-Aksoy] The tics UZDoom plays its map before the first vantage, or before a pinned scenario's, long enough for our launch to pause before that tic.
export const SETTLE_TICS = 70;
export const PINNED_SETTLE_TICS = 350;
// [Doruk-Aksoy] UZDoom's backend a scenario is judged against unless its side names another: OpenGL, the reference parity is judged against first.
export const DEFAULT_BACKEND = "gl";
// [Doruk-Aksoy] Settings our launch takes beside a UZDoom side, so both draw the same view: the parity pins, no crosshair, and our paused frame at the tic's end as UZDoom's cl_capfps draws it.
export const OURS_BESIDE_UZDOOM = Object.freeze({ ...matchedCvars("ours"), crosshair: 0, fua_debug_ticfrac: 1000 });
// [Doruk-Aksoy] Settings UZDoom takes as its side: no crosshair or weapon, every frame drawn at the tic as our paused capture is (cl_capfps), the player coloured by color as ours is (colorset -1), our smart sprite clip (UZDoom defaults to an anamorphosis ours lacks), then the parity pins.
export const UZDOOM_BASE = Object.freeze({ crosshair: 0, r_drawplayersprites: 0, cl_capfps: 1, colorset: -1, gl_spriteclip: 1, ...matchedCvars("uzdoom") });

// [Doruk-Aksoy] Our settings UZDoom names otherwise: r_lightmode's numbers are UZDoom's ELightMode, which gl_maplightmode takes as they are, and its gl_lights is a dead stub beside r_dynlights.
export const UZDOOM_RENAMED = Object.freeze({ r_lightmode: "gl_maplightmode", r_lights: "r_dynlights" });
// [Doruk-Aksoy] Our r_ settings UZDoom names gl_ with the same values.
export const UZDOOM_GL_NAMED = Object.freeze(new Set(["billboard_faces_camera", "billboard_mode", "billboard_particles", "brightfog", "distfog",
  "enhanced_nightvision", "enhanced_nv_stealth", "fogmode", "fuzztype", "interpolate_model_frames", "light_particles", "light_sprites",
  "mask_sprite_threshold", "mirror_envmap", "mirrors", "noskyboxes", "notexturefill", "particles_style", "sclipfactor", "sclipthreshold", "seamless",
  "sprite_blend", "spriteclip", "texture_filter", "texture_filter_anisotropic", "texture_hqresize_fonts", "texture_hqresize_maxinputsize",
  "texture_hqresize_sprites", "texture_hqresize_targets", "texture_hqresize_textures", "usecolorblending", "weaponlight"]));

// [Doruk-Aksoy] A setting's name as UZDoom knows it, or null for one of ours alone (fua_).
export function ComputeUzdoomCvarName(name) {
  if (/^fua_/i.test(name)) return null;
  if (UZDOOM_RENAMED[name]) return UZDOOM_RENAMED[name];
  const m = /^r_(.+)$/.exec(name);
  return m && UZDOOM_GL_NAMED.has(m[1]) ? `gl_${m[1]}` : name;
}

// [Doruk-Aksoy] Our settings whose one number UZDoom splits in two: r_texture_hqresize's scaler and factor (0 off, 1-3 scaleNx, 4-6 hqNx, 7-9 hqNx MMX).
export const UZDOOM_SPLIT = Object.freeze({
  r_texture_hqresize: (v) => {
    const n = Number(v) >= 1 && Number(v) <= 9 ? Math.trunc(Number(v)) : 0;
    return [["gl_texture_hqresizemode", n ? Math.ceil(n / 3) : 0], ["gl_texture_hqresizemult", n ? ((n - 1) % 3) + 2 : 1]];
  },
});

// [Doruk-Aksoy] One of our settings as the UZDoom settings it becomes: renamed, split, or none for one of ours alone.
export function ComputeUzdoomSettings(name, value) {
  if (UZDOOM_SPLIT[name]) return UZDOOM_SPLIT[name](value);
  const renamed = ComputeUzdoomCvarName(name);
  return renamed ? [[renamed, value]] : [];
}

// [Doruk-Aksoy] A side's cvars as UZDoom takes them.
export function ComputeUzdoomCvars(cvars = {}) {
  return Object.fromEntries(Object.entries(cvars).flatMap(([k, v]) => ComputeUzdoomSettings(k, v)));
}

// [Doruk-Aksoy] Lines UZDoom's side skips: our launch starts in god mode (play's CHEATS) and UZDoom's does not, so the `god` that turns ours off would turn UZDoom's on.
export const UZDOOM_SKIPPED = Object.freeze(new Set(["god"]));

// [Doruk-Aksoy] A side's console lines as UZDoom runs them: a setting's name renamed, a line for one of ours alone or in UZDOOM_SKIPPED dropped.
export function ComputeUzdoomCommands(lines = []) {
  return lines.flatMap((line) => {
    const [head, ...rest] = String(line).trim().split(/\s+/);
    if (UZDOOM_SKIPPED.has(head)) return [];
    if (UZDOOM_SPLIT[head] && rest.length === 1) return ComputeUzdoomSettings(head, rest[0]).map((s) => s.join(" "));
    const name = ComputeUzdoomCvarName(head);
    return name ? [[name, ...rest].join(" ")] : [];
  });
}

const num = (v) => Number(v).toFixed(4);

// [Doruk-Aksoy] A vantage's ZScript case: where player.setpos would stand ours, the height only when it names one and the facing only when it names one.
export function ComputeVantageCase(at, i) {
  const angle = at.angle ?? at.yaw;
  const z = at.z === undefined ? "0, false" : `${num(at.z)}, true`;
  const facing = angle === undefined ? "0, false" : `${num(angle)}, true`;
  return `\t\tcase ${i}: Stand(mo, ${num(at.x)}, ${num(at.y)}, ${z}, ${facing}, ${num(at.pitch || 0)}); break;`;
}

// [Doruk-Aksoy] The ZSCRIPT lump: an event handler standing the player at vantage i the tic the chain sets fua_at to i, logging the map tic it did so, as player.setpos does ours (feet on the floor unless asked higher, still and idle as a teleport leaves it, the view's interpolation reset).
export function ComputeVantageZscript(vantages) {
  return `version "4.10"

class FuaVantage : EventHandler
{
	int seen;

	override void OnRegister() { seen = -1; }

	override void WorldTick()
	{
		let req = CVar.FindCVar("${VANTAGE_EVENT}");
		if (req == null) return;
		int i = req.GetInt();
		if (i == seen) return;
		seen = i;
		let mo = players[consoleplayer].mo;
		if (i < 0 || mo == null) return;
		switch (i)
		{
${vantages.map((v, i) => ComputeVantageCase(v.at, i)).join("\n")}
		}
		Console.Printf("${VANTAGE_EVENT} %d %d", i, level.maptime);
	}

	static void Stand(PlayerPawn mo, double x, double y, double z, bool haveZ, double angle, bool haveAngle, double pitch)
	{
		mo.SetOrigin((x, y, haveZ ? z : mo.pos.z), false);
		mo.SetZ(haveZ && z > mo.floorz ? z : mo.floorz);
		if (haveAngle) mo.angle = angle;
		mo.pitch = pitch;
		mo.vel = (0, 0, 0);
		if (mo.player) mo.player.vel = (0, 0);
		mo.PlayIdle();
		mo.ClearInterpolation();
	}
}
`;
}

// [Doruk-Aksoy] The MAPINFO lump that adds the handler beside a scenario's own.
export const VANTAGE_MAPINFO = "GameInfo\n{\n\tAddEventHandlers = \"FuaVantage\"\n}\n";
// [Doruk-Aksoy] The CVARINFO lump declaring the setting the chain stands the player by, unset until the first vantage, a client setting since a server one reaches the handler as a net command a varying tic or two after the chain sets it.
export const VANTAGE_CVARINFO = `nosave int ${VANTAGE_EVENT} = -1;\n`;

// [Doruk-Aksoy] Vantage i's picture name, written in UZDoom's working folder.
export const ComputeVantageShotName = (i) => `fua_v${i}`;

// [Doruk-Aksoy] The command chain one UZDoom run plays: the side's commands once the map has played `settleTics`, then each vantage stood at, held, its own commands run and its picture taken, then quit.
export function ComputeVantageChain(vantages, { settleTics = SETTLE_TICS, holdTics = HOLD_TICS, commands = [], atVantage = [] } = {}) {
  const each = vantages.flatMap((v, i) => [`${VANTAGE_EVENT} ${i}`, `wait ${holdTics}`, ...atVantage, "wait 1", `screenshot ${ComputeVantageShotName(i)}`, "wait 2"]);
  return [`wait ${settleTics}`, ...commands, ...each, "wait 35", "quit"].join(";");
}

// [Doruk-Aksoy] The map tic UZDoom stood at each vantage, by index, from its log's fua_at lines.
export function ComputeVantageTics(log) {
  const out = {};
  for (const m of String(log).matchAll(new RegExp(`^${VANTAGE_EVENT} (\\d+) (\\d+)`, "gm"))) out[Number(m[1])] = Number(m[2]);
  return out;
}

// [Doruk-Aksoy] Whether the first `count` vantages' logged tics are evenly spaced, as the chain stands them, so each picture lands the hold after the tic logged for it.
export function ComputeVantageTicsEven(byIndex, count) {
  const tics = Array.from({ length: count }, (_, i) => byIndex[i]);
  if (tics.some((t) => t === undefined)) return false;
  return tics.every((t, i) => i < 2 || t - tics[i - 1] === tics[1] - tics[0]);
}

// [Doruk-Aksoy] What makes a UZDoom side's frames: its build, the scenario's file, map, vantages, the side's settings, the picture size, and the handler, its CVARINFO and base settings every side runs with; equal keys give equal frames.
export function ComputeUzdoomFrameKey({ exeStamp, fileBytes, map, vantages, side, size, chain, script = ComputeVantageZscript(vantages), cvarinfo = VANTAGE_CVARINFO, base = UZDOOM_BASE }) {
  const h = crypto.createHash("sha1");
  h.update(String(exeStamp));
  h.update(fileBytes);
  h.update(JSON.stringify({ map, vantages: vantages.map((v) => v.at), side, size, chain, script, cvarinfo, base }));
  return h.digest("hex");
}

// [Doruk-Aksoy] A side's settings split by where UZDoom takes them: `+name value` on its command line, or as console lines once the map is up for a value starting with "-", which its command line reads as a switch of its own.
export function ComputeUzdoomCvarPlacement(cvars) {
  const entries = Object.entries(cvars);
  const late = ([, v]) => String(v).startsWith("-");
  return { args: entries.filter((e) => !late(e)).flatMap(([k, v]) => [`+${k}`, v]), lines: entries.filter(late).map(([k, v]) => `${k} ${v}`) };
}

// [Doruk-Aksoy] UZDoom's pictures of `map` at every vantage, as { files: { vantage name: path }, tics: { vantage name: map tic } }, from the cache when nothing that makes them changed.
// [Doruk-Aksoy] `side` is the scenario's UZDoom side: its name, and optionally cvars, commands (once the map is up), atVantage (before each picture), backend and pinned (a longer settle, for a scenario our launch pins to UZDoom's tics).
export async function uzdoomVantageFrames({ name, filePath, iwad, map, vantages, side = {}, size, exe = uzdoomExe(), cacheRoot = path.join(os.tmpdir(), "fua-uzdoom-frames"), run = runUzdoomBesideIn }) {
  const backend = side.backend || DEFAULT_BACKEND;
  const placed = ComputeUzdoomCvarPlacement({ ...UZDOOM_BASE, ...(side.cvars || {}) });
  const dir = path.join(cacheRoot, `${name}-${map}-${side.name || "uz"}`);
  // [Doruk-Aksoy] The negative settings from a cfg the chain execs, since a "-1" anywhere in the chain's one command line ends it.
  const cfg = path.join(dir, "fua-cvars.cfg").replace(/\\/g, "/");
  const late = placed.lines.length ? [`exec ${cfg}`] : [];
  const chain = ComputeVantageChain(vantages, { settleTics: side.pinned ? PINNED_SETTLE_TICS : SETTLE_TICS, commands: [...late, ...(side.commands || [])], atVantage: side.atVantage });
  const stat = fs.existsSync(exe) ? fs.statSync(exe) : null;
  if (!stat) throw new Error(`no UZDoom at ${exe}; build it or set FUACTL_UZDOOM`);
  const key = ComputeUzdoomFrameKey({ exeStamp: `${exe}|${stat.size}|${stat.mtimeMs}`, fileBytes: fs.readFileSync(filePath), map: `${iwad || ""}|${map}`, vantages, side: { ...side, backend }, size, chain, base: { ...UZDOOM_BASE, late: placed.lines, switches: UZDOOM_SWITCHES } });
  const files = Object.fromEntries(vantages.map((v, i) => [v.name, path.join(dir, `${ComputeVantageShotName(i)}.png`)]));
  const record = path.join(dir, "frames.json");
  const kept = fs.existsSync(record) ? JSON.parse(fs.readFileSync(record, "utf8")) : null;
  if (kept && kept.key === key && Object.values(files).every((f) => fs.existsSync(f))) return { files, tics: kept.tics };

  fs.rmSync(dir, { recursive: true, force: true });
  fs.mkdirSync(dir, { recursive: true });
  if (late.length) fs.writeFileSync(cfg, placed.lines.join("\n") + "\n");
  const vantageWad = path.join(dir, "fua-vantage.wad");
  fs.writeFileSync(vantageWad, wad([{ name: "MAPINFO", data: VANTAGE_MAPINFO }, { name: "CVARINFO", data: VANTAGE_CVARINFO }, { name: "ZSCRIPT", data: ComputeVantageZscript(vantages) }]));
  const { log, dir: ran } = await run({ exe, iwad, files: [filePath, vantageWad], map, chain, dir: path.join(dir, "run"), backend, extra: placed.args, size: { width: size[0], height: size[1] }, timeoutMs: 60000 + 2000 * vantages.length });
  const tail = log.split("\n").slice(-8).join("\n");
  if (!uzdoomEntered(log, map)) throw new Error(`UZDoom never entered ${map}:\n${tail}`);
  const byIndex = ComputeVantageTics(log);
  // [Doruk-Aksoy] A pinned side whose log slipped would pin ours to tics UZDoom never pictured, so it fails before its frames are kept.
  if (side.pinned && !ComputeVantageTicsEven(byIndex, vantages.length)) throw new Error(`UZDoom's vantage tics on ${map} are uneven (${Object.values(byIndex).join(", ")}), so its pictures are not at the tics it logged`);
  const tics = {};
  vantages.forEach((v, i) => {
    const shot = path.join(ran, `${ComputeVantageShotName(i)}.png`);
    if (!fs.existsSync(shot)) throw new Error(`UZDoom gave no picture at ${v.name} on ${map}:\n${tail}`);
    const got = pngSize(fs.readFileSync(shot).subarray(0, 32));
    if (!got || got.width !== size[0] || got.height !== size[1]) throw new Error(`UZDoom's picture at ${v.name} is ${got ? `${got.width}x${got.height}` : "no PNG"}, not ${size[0]}x${size[1]}`);
    fs.copyFileSync(shot, files[v.name]);
    tics[v.name] = byIndex[i] ?? null;
  });
  if (Object.values(files).every((f) => isBlankImage(decodePNG(f)))) throw new Error(`UZDoom's ${backend} pictures of ${map} are all blank`);
  fs.writeFileSync(record, JSON.stringify({ key, tics }));
  return { files, tics };
}
