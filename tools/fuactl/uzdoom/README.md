# Checking against UZDoom

These harnesses run the same generated pk3 in a UZDoom build and in ours and compare what each shows. UZDoom is
`FUACTL_UZDOOM`, else `UZDoom-build/Release/uzdoom.exe` beside the repository, built out of tree from a UZDoom
checkout with Visual Studio's cmake (`cmake --build <UZDoom-build> --config Release --parallel 8`). Ours is
`FUACTL_ENGINE`, else the staged build. Run them from `tools/fuactl`.

`fuactl parity [--only a,b] [--port P] [--api …] [--uzdoom-backend …]` runs every harness one at a time, each in a
process of its own that is killed with everything it started after `--limit-min` minutes (20 by default), and prints
a verdict line each, with every harness's output in a log of its own. Use it for an unattended run: sectorlightparity
once printed its results and then never exited, stalling a plain loop for two hours (not reproduced in five reruns),
and a hung harness's line says whether it had reached `process.exit`.

- `src/uzdoom.mjs` runs UZDoom on a hidden desktop, muted, windowed, on a fresh config in the run's folder:
  `runUzdoom` returns its log, `uzdoomScreenshot` its picture of a map. `fuactl uzdoom --file a.pk3 --map MAP01 --chain "..."`
  does the same from the command line.
- `shots.mjs` takes each engine's picture of a map; ours through `fuactl launch` on a port of its own, quit by port.
- A scenario can run in UZDoom too, as `node scenarios/acsparity.mjs --uzdoom` (on the ACS branches) judges UZDoom's ACS answers.
  `node scenarios/decorateuzdoom.mjs --uzdoom` does the same for the DECORATE checks, by the verdict each logs.

Traps the module handles:
- UZDoom's `wait` only delays the rest of its own command string, so `+wait 70 +screenshot +quit` quits at once; the
  chain is one string, `+wait 70;screenshot;wait 35;quit`.
- `+logfile` takes a bare name and writes `log-<name>.txt` in the working directory (a 4.14 release writes the bare
  name itself; `logFileIn` reads either), so UZDoom runs in the output folder; a path makes it print "Could not start
  log" and write nothing.
- UZDoom stops its game while its window isn't active (`i_pauseinbackground`), and the launcher never activates it,
  so a run stalled whenever Windows called it inactive; every run sets `+i_pauseinbackground 0`.
- A stale `LIB` (a removed MSVC folder) fails PowerShell's Add-Type, so the launcher clears it.
- UZDoom skips drawing while its window isn't active (`vid_activeinbackground`, `d_main.cpp`), so every run sets it to 1.

## Ours on Vulkan and OpenGL, and UZDoom's backend

Each harness runs ours on both of the backend's APIs by default, and holds each to UZDoom on its own.
`--api vulkan|opengl` runs one of them. Our launch must name the API asked for (`dumprenderer`'s `backend_api`), so a
build without the OpenGL device, which runs Vulkan on `-opengl`, fails rather than passing as OpenGL.

UZDoom runs on OpenGL, the reference parity is judged against first, unless `--uzdoom-backend vulkan` asks
otherwise. It runs on a hidden desktop of its own (`src/uzdoom-launch.ps1`), so none of its windows ever shows. The command chain loads the map a tic in (`+wait 1;map MAP01;…`):
a `+map` of its own is a startup warp, after which UZDoom's OpenGL (and GZDoom's) draws only black, and a chain that
starts with `+map` is taken whole as the map's name. A picture counts only when UZDoom logged entering its map (a title
screen is not blank), and a blank one is an error rather than a match.

A pk3 holding a DECORATE flag the build lacks stops our engine on a fatal dialog, so `lightparity` needs a build
with #424.

Results with the OpenGL device (branch opengl-device, 2026-11-25), against UZDoom's Vulkan:

| Map | UZDoom | ours Vulkan | ours OpenGL |
| --- | --- | --- | --- |
| lightparity MAP01, intensity 0.5 / 1 / 2 | 0.52 / 1 / 1.95 | 0.50 / 1 / 2.00 | 0.50 / 1 / 2.00 |
| lightparity MAP02, dontlightactors | 0.06 | 0.00 | 0.00 |
| lightparity MAP03, dontlightothers | 0.02 | 0.00 | 0.00 |
| objparity MAP01 and MAP02 | same orientation, v flip and winding | pixel-identical to ours on OpenGL | pixel-identical to ours on Vulkan |

Never puke a script that crashes UZDoom (acsparity's script 2, `DamageActor` on a missing tid): its crash dialog
opens on the hidden desktop, where no one can close it, so the run waits out its whole timeout and logs nothing.

# OBJ models

`node uzdoom/objparity.mjs <out.pk3> [--shots]` writes an OBJ axes model (+X STARTAN2, +Y COMPBLUE, +Z BROWN1, hub
FLAT23) and the `objmodel` scenario's prism, seen from a player start (MAP01 south, MAP02 north-east); `--shots` takes
both engines' pictures of each map, to compare by eye. `CULL=1` adds FORCECULLBACKFACES, which shows whether the two
engines wind triangles the same way.

Result for the OBJ port (ab069f5d): orientation, v flip and winding match; the only differences are UZDoom's own
bugs the port fixes (faces before the first usemtl shift its surfaces; faces past four corners are cut).

# GLDEFS light parity

`node uzdoom/lightparity.mjs [--port 7875] [--only MAPxx]` builds one black map per light property, screenshots each in
UZDoom and in the staged build, and compares each lit spot's added brightness over its map's reference spot (exit 0
within 15%, or 0.1 near zero). Spots are the brightest 50 pixels of a picture zone, since UZDoom screenshots at its
own window size and field of view. Add a `CASES` entry per new light property, and run it on the old build first.

| Map | Property | UZDoom | ours | build before |
| --- | --- | --- | --- | --- |
| MAP01 | intensity 0.5 / 1 / 2 on a wall | 0.52 / 1 / 1.95 | 0.50 / 1 / 2.00 | 1 / 1 / 1 |
| MAP02 | dontlightactors on a carried light, sprite brightness | 0.06 | 0.00 | 1.00 |
| MAP03 | dontlightothers, a bare sprite 64 units from the carrier | 0.02 | 0.00 | 0.51 |
| MAP21 | additive 1 white light against a plain one, 0.5 grey wall (added after the texture) | 0.42 | 0.43 | 0.18 |
| MAP22 | red subtractive dip against a white one, lit grey room (`dip` measure: length - colour) | 0.91 | 0.91 | 0.32 |

# Model parity

`node uzdoom/modelparity.mjs [--port 7874] [--only MAP01]` (needs `src/quakemodel.mjs`, from PR #425
on) builds an MD3 map (MAP01) and an MD2 map (MAP02), each with keyframe 0, keyframe 1 and an actor blending
between them, in a full-bright grey room. An ENTER script gives the player a time freezer 17 tics in, so both engines
hold the same blend (both drop the tic fraction while frozen); the blending actor starts on a one-tic state, since a map
thing's first state starts at a random tic the two engines' RNGs need not agree on. Each block is found as a run of
skin-coloured columns between the top eighth (our PAUSE banner) and the status bar, and compared by width over height,
lean, and the blend its height shows (32 + 16t over 32). Launches are shared with `lightparity.mjs` in
`shots.mjs`.

| Map | UZDoom | ours (GPU model path, #425) |
| --- | --- | --- |
| MAP01 MD3, keyframe 1 lean / height ratio | -0.447 / 1.492 | -0.446 / 1.505 |
| MAP01 MD3, blend 17 tics into 35 | 0.475 | 0.484 |
| MAP02 MD2, keyframe 1 lean / blend | -0.447 / 0.475 | -0.446 / 0.484 |

# Sprite flips

`node uzdoom/flipparity.mjs [--port P] [--api vulkan|opengl|both]` draws a four-colour sprite (red, green, blue, yellow
by quarter) plain, XFLIP, YFLIP and both, and an eight-rotation sprite (each rotation a colour beside a white half)
facing east plain, SPRITEFLIP and SPRITEFLIP with XFLIP, from a player south of them. Each sprite is read by the colour
in each quarter, so a mirror, an upside-down picture and the rotation seen all show; ours must read as UZDoom's. UZDoom's
OpenGL now and then shows the room without its sprites, so a picture with none readable is taken again, up to three times.

| Build | plain, XFLIP, rotation, SPRITEFLIP, SPRITEFLIP+XFLIP, YFLIP, XFLIP+YFLIP |
| --- | --- |
| UZDoom OpenGL | RGBY GRYB OWOW WBWB BWBW BYRG YBGR |
| ours Vulkan, and legacy GL | the same |
| ours without the flip renderer work | RGBY RGBY OWOW OWOW OWOW RGBY RGBY |

# Mirror and light flags

`node uzdoom/mirrorlightparity.mjs [--port P] [--api vulkan|opengl|both]` reads three maps. MAP01 puts three solid
sprites behind the player, in front of a line mirror (Line_Mirror): red plain, yellow INVISIBLEINMIRRORS, blue
ONLYVISIBLEINMIRRORS. MAP02 puts them in front of the player with no mirror. MAP03 has two grey sprites beside a red
PointLight in a black room, plain and NODYNAMICLIGHTING. The colour reader leaves out runs under 16 columns wide, which
drops the player's own small reflection.

| Map | UZDoom OpenGL | ours Vulkan, and legacy GL | ours without the hooks |
| --- | --- | --- | --- |
| MAP01, mirror | RB | RB | RYB |
| MAP02, direct | RY | RY | RYB |
| MAP03, light | lit unlit | lit unlit | lit lit |

# Roll pivot

`node uzdoom/rollparity.mjs [--port P] [--api vulkan|opengl|both]` floats three copies of flipparity's four-colour sprite
80 units up: unrolled, ROLLSPRITE rolled a quarter turn by `A_SetRoll(90)`, and the same with ROLLCENTER. Each rolled
one reads by its quarters and by how far its middle drops below the unrolled one's, in the unrolled one's heights.
UZDoom rolls about the actor's origin unless ROLLCENTER (uzdoom@cc8d84cd), so the origin roll drops half a height.

# Square pixels

`node uzdoom/squareparity.mjs [--port P] [--api vulkan|opengl|both]` floats six copies of flipparity's four-colour
sprite: plain, SQUAREPIXELS, SQUAREPIXELS with STRETCHPIXELS, ROLLSPRITE level, the same with STRETCHPIXELS, and
ROLLSPRITE a quarter turn, the rolls about their middles. Each after the plain one reads by its quarters and by its
width and height over the plain one's. UZDoom draws a rolled or SQUAREPIXELS sprite with the map's 1.2 pixel stretch
undone (uzdoom@7ef6fa97, 586e8995, 5895f9b1), about 1.095 wide and 0.913 tall, and the quarter turn about 1.46 by 0.69;
STRETCHPIXELS keeps the plain shape (uzdoom@fa467073).

# Face camera

`node uzdoom/faceparity.mjs [--port P] [--api vulkan|opengl|both] [--ours-cvar k=v,...] [--no-flags]` floats five copies
of flipparity's four-colour sprite in a row 512 ahead: BILLBOARDFACECAMERA, BILLBOARDNOFACECAMERA, a plain one dead
ahead, a plain one and BILLBOARDFACECAMERA again. Each reads by its width over the middle one's: a sprite turned to face
the camera at bearing b is 1 / cos b wider, about 1.25 and 1.175 here. It runs with UZDoom's gl_billboard_faces_camera
off, on, and on with hw_force_cambbpref, ours with r_billboard_faces_camera and r_force_cambbpref. `--no-flags` leaves the
flags out for a build without them, and `--ours-cvar fua_dg_gpusprites=0` draws ours on the CPU path.

# Classic transparency

`node uzdoom/transparity.mjs [--port P] [--api vulkan|opengl|both] [--ours-cvar k=v,...] [--no-flags]` draws flipparity's
four-colour sprite as a mod's ZDOOMTRANS actor at alpha 0.5, as the stock additive PlasmaBall (spawned at rest, its frames
replaced), as a plain actor at alpha 0.5 and as a still, unflagged Lost Soul subclass drawing the style it inherits (opaque
since uzdoom@a245e4fa), each read by its opacity from its red quarter's green against the room's (1 opaque, 0.5 half,
0 additive). It runs r_vanillatrans 0, 1, -1, 2 and 3, mode 2 again with a DEHACKED patch to the Lost Soul and mode 3 again
without the mod's flag, each engine exec'ing a file with the mode, since a command line reads "-1" as the next parameter.
`--no-flags` leaves our pk3's flag out for a build without it.

# Sector glow

`node uzdoom/glowparity.mjs [--port P] [--api vulkan|opengl|both]` stands in a dim grey room per case and reads its far wall and a
grey post in bands of colour: a floor's and a ceiling's own glow from UDMF keys, a GLDEFS-glowing flat alone and turned off by
`floorglowcolor -1`, and an OPEN script's `SetSectorGlow` colour, its black (the flat's glow) and its off. A build without
features/sector-glow fails all but the two flat-glow cases.

# Sector fog density

`node uzdoom/fogdensityparity.mjs [--port P] [--api vulkan|opengl|both] [--modes 0,1,2,3,4,8] [--fogs 1,2] [--only MAP03]` stands in a
long grey room per case and reads its far wall and three floor distances in colour, in every (fog mode, light mode) pair both
engines have, as sectorlightparity does: coloured fog at the level's density and at UDMF `fogdensity` 40, 400 and 200 in a bright
room, black fog at 300, an OPEN script's `SetFogDensity` 40 and its 0 over a map's 400, a fuzzy sprite (`gl_fuzztype 0`, the
shadow) in density 40, read at the sprite, and a skybox room's density 100 under a sky ceiling, read in the sky. A build without
features/fog-density fails every case but the level's density, the script's 0 and the ones its light mode ignores.

# Music

`node uzdoom/musicparity.mjs [--port P]` puts one MIDI song in a pk3 under a lump per synth and runs `writewave` on
OPL, ADL, OPN, Timidity++ and FluidSynth in both engines at 44100 Hz, with `opl_core 3` and FluidSynth's reverb and
chorus off. Every wave must match UZDoom's byte for byte. `writewave` hands the synth's name to it as a soundfont name,
which finds nothing and falls back to the first soundfont found, so UZDoom's config searches only `tools/soundfonts`,
the folder ours finds first. Ours writes its waves in its binary's folder, and the harness moves them into the run's.

# DECORATE view and drawing properties

Each takes `[--port P] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]` and compares ours with UZDoom's picture.

- `althudiconparity.mjs`: the alternative HUD draws an item's `Inventory.AltHUDIcon` (magenta) and a plain item's icon
  (blue), never the icon the first replaces (cyan).
- `camerafovparity.mjs`: a `CameraFOV 45` camera draws a magenta block tan 45 over tan 22.5 times as wide as a default one.
- `weaponscaleparity.mjs`: a weapon at `WeaponScaleX 2`, `WeaponScaleY 2.4` draws twice as wide and tall as an unscaled
  one, each the size UZDoom draws.
- `distancecheckparity.mjs` and `renderfeatureparity.mjs`: blocks built by `blocks.mjs`, read by which colours show,
  for `DistanceCheck` against a CVARINFO int and for `RenderRequired`/`RenderHidden` (as numbers, which UZDoom's DECORATE
  needs).

# DECORATE sprite copies and sprayed decals

Each takes `[--port P] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]` and compares ours with UZDoom's picture.

- `copyspriteframeparity.mjs`: `blocks.mjs` blocks that spawn a hidden source and `A_CopySpriteFrame` its sprite. The
  copy is drawn cyan, the `CPSF_NOSPRITE` copy (yellow) stays unseen, and a plain magenta block shows the picture works.
  A block's `states` and `defs` give it its own Spawn states and extra actors.
- `spraydecalparity.mjs`: three sprayers 100 units from a grey wall `A_SprayDecal` a scorch. One sprays level, one
  pitched 10 degrees down and one falls short at 50. Each third of the picture must show a mark where UZDoom's does, at
  its height within 6 rows.

# DECORATE sprite offsets and view angles

Each takes `[--port P] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]` and compares ours with UZDoom's picture.

- `spriteoffsetparity.mjs`: four copies of flipparity's four-colour sprite float in a row: plain, `A_SpriteOffset(24, 16)`,
  and the same with `FLIPSPRITEOFFSETX` and with `FLIPSPRITEOFFSETY`. Each middle must sit within 0.006 of the picture of
  UZDoom's: +X moves right and +Y down, and each flag turns its own axis round.
- `viewanglesparity.mjs`: a camera actor per map takes every player's view (`ChangeCamera`) and turns it with
  `A_SetViewAngle(10)`, `A_SetViewPitch(10)`, `A_SetViewRoll(15)`, or `ABSVIEWANGLES` with an absolute angle of 100 and
  pitch of -8. A magenta block right of its sight line must move off MAP01's spot as UZDoom's does, within 0.004 of the
  picture. Positions are not compared directly, since a camera's eye sits about 0.006 of the picture lower in ours.
