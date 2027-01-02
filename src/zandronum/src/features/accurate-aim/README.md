# features/accurate-aim: shots land on the crosshair

`sv_accuratecrosshair` (`zadmflags` bit 30, `ZADF_ACCURATE_CROSSHAIR`, off by default) is Q-Zandronum's server setting of
the same name. Its bit there is 18, which is `sv_nounlaggedbfgtracers` here, so copy the setting by name and never the
raw `zadmflags` number.

Without it a player's bullets leave 5 units under the eye and missiles 9 (Doom's player class), parallel to the view, so they
land that far under the crosshair.

- **Hitscans and autoaim** start from the eye (`HitscanZ`), which `P_LineAttack`, `P_AimLineAttack`, `P_LinePickActor` and
  `A_CheckLOF` share, so autoaim always measures from where the shot leaves. Melee is a hitscan too.
- **Missiles** (`P_SpawnPlayerMissile`) and **rails** (`P_RailAttack`) still leave from the weapon. A trace from the eye along
  the shot's own aim, autoaim and spread counted in, finds what it is aimed at, and the shot is turned to meet it.
- Anything nearer than 64 units turns a shot no further (`kNearestAim`), so a wall in the player's face never fires it sideways.
- The trace looks past what the shot flies through: allies under `sv_shootthroughallies`, ghosts, spectral actors, its
  own species and `ThruBits`.

Where it differs from Q-Zandronum:

- The turn is worked out from the muzzle and the aimed point (`ComputeMuzzleAim`). Theirs divides the side offset by the
  cosine of the facing angle, and traces along the player's view even for a shot fired off it.
- Theirs leaves autoaim at the old height.
- A missile's middle meets the point, not its bottom.

Not covered:

- View bob, as in Q-Zandronum: the eye's height leaves it out, so while running at the default `movebob` a shot can pass up to
  8 units over or under the crosshair's point. A player who wants exact aim on the move sets `cl_viewbob 0`, which stills the
  view and leaves the weapon bobbing.
- `A_ThrowGrenade`, which keeps its own arc.

The server decides every shot; clients run the same code on the synced flag for the puffs, decals and rails they predict.

ACS reads it with `GetCVar("sv_accuratecrosshair")`. A mod that fires from a height of its own should read it too.

## In-engine hooks

- `doomdef.h`, `d_main.cpp`: the flag and its cvar. `wadsrc/static/menudef.txt`, `features/server-browser`'s `flaghelp_compute.cpp`: its row and tooltip.
- `p_map.cpp`: `HitscanZ` in the three functions above, and `FromMuzzle` in `P_RailAttack`, whose `RailPasses` `ProcessRailHit` shares.
- `p_mobj.cpp`: `MissileFromMuzzle` in `P_SpawnPlayerMissile`.
- `thingdef/thingdef_codeptr.cpp`: `A_CheckLOF`. `features/aimassist`: the height it aims from.

Scenarios: `accurateaim` and `netaccurateaim`.
