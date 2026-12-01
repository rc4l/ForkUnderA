# mbf21

MBF21 and DSDHacked support: the DeHackEd extensions, the MBF21 codepointers and MBF's monster AI. Most of the port
lives in place in `d_dehacked.cpp` and `thingdef/thingdef_codeptr.cpp`. This folder holds the pure rules those files
call, and the conformance patch.

## Smart monster move

MBF's `P_SmartMove` (killough 9/98), as UZDoom has it (uzdoom@d15f450fe, 196a4c0b3, c2a2e08f0, with 34dc20451's
hurting floors). A walker with `AVOIDHAZARDS`, or on a level with `compat_avoidhazards`, gives up its direction when a
step puts it under a moving crusher or on a floor that hurts it: always for a serious hazard, 200 times in 256 for a
moderate one. A walker with `STAYONLIFT`, or on a level with `compat_stayonlift`, gives up its direction 230 times in 256
when a step takes it off a lift whose first tag its live target's sector shares. A lift is an active plat, or a sector a
repeatable `Plat_DownWaitUpStay`, `Plat_DownWaitUpStayLip`, `Plat_UpWaitDownStay`, `Plat_UpNearestWaitDownStay` or
type 1 `Generic_Lift` line tags. Like UZDoom, it cannot see lifts that scripts run.

The MBF compatibility preset (`compatmode 5`) sets both bits; `compat_avoidhazard` and `compat_stayonlift` set them alone.
Only the server decides: clients keep walking until the server's `MoveThing` gives the new direction.

## DeHackEd flags that follow the actor

uzdoom@9082ef7d. A bounce DeHackEd gives (a patch's `BOUNCES` bit, or MBF21's `A_AddFlags`) is marked `BOUNCE_DEH`. Its
factors are MBF's, read from the actor's flags when it bounces: 100% with NOGRAVITY, 85% with FLOAT and DROPOFF, 70%
with FLOAT, 45% otherwise, and 50% off walls. Adding or removing MISSILE switches it between Doom's classic flat
bounce and the grenade one. A thinking MBF bouncer that floats may rise to ledges, as `CANJUMP` lets an actor, for as
long as it has those flags. `A_AddFlags` with `BOUNCES` also gives what a patch's `BOUNCES` gives (VULNERABLE,
NOBLOCKMONST, FORCERADIUSDMG, DONTHARMCLASS, no rocket trail), and `A_RemoveFlags` takes it away again.
`A_JumpIfFlagsSet` reads `BOUNCES` as a DeHackEd bounce. Boom's two colour bits set, clear and read the standard
translation they name. A server sends the changed translation; the dropped rocket trail is not sent, since no
command carries an actor's effects.

## Files

- `computation/smartmove_compute` — the smart move's rules: which sectors endanger a walker, which lines mark lifts, the
  tag match, and when a walker turns, each roll taken only where MBF's short circuit reaches it.
- `computation/dehflags_compute` — MBF's bounce factors and jumping from the current flags, the bounce type MISSILE
  picks, and the colour bits' levels.
- `dehflags.h` — `GetMBFBounceFactor`, `GetWallBounceFactor` and `CanJump` over an actor.
- `computation/mbf21_flags_compute` — the "MBF21 Bits" mnemonics and bits.
- `computation/dehacked_fields_compute` — DeHackEd thing fields to stored values.
- `computation/dehacked_pool_compute` — DEHEXTRA and DSDHacked numbering.
- `computation/damage_groups_compute` — infighting, projectile and splash groups.
- `computation/fov_compute` — the codepointers' field-of-view cone.
- `computation/hitscan_spread_compute` — the parameterized bullet attacks' spread.
- `conformance/` — a patch that exercises the whole MBF21 and DSDHacked parse surface.

## In-engine hooks (smart move)

- `p_enemy.cpp`: `P_IsOnLift`, `P_IsUnderDamage`, `P_CheckTags`, `P_SmartMove` and `fua_dev_smartmove` (a dev-mode
  count of its turns); `P_TryWalk`, `A_Wander` and `A_DoChase` move through `P_SmartMove` on the server.
- `p_enemy.h`: `P_SmartMove`.
- `p_spec.cpp`: `P_SpawnSpecials` marks lift sectors.
- `r_defs.h`: `SECF_LIFT`.
- `doomdef.h`: the comments of `COMPATF2_AVOIDHAZARDS` and `COMPATF2_STAYONLIFT`.
- `d_main.cpp`: `compat_avoidhazard`, `compat_stayonlift`, and both bits in `compatmode 5`.
- `thingdef/thingdef_data.cpp`: the `AVOIDHAZARDS` and `STAYONLIFT` rows.

## In-engine hooks (DeHackEd flags)

- `d_dehacked.cpp`: `PatchThing`'s `BOUNCES`, `DEH_ChangeVanillaFlags` and `DEH_CheckVanillaFlags`.
- `p_map.cpp`: `FSlide::BounceWall` and `P_BounceActor` take `GetWallBounceFactor`, `P_BounceActor`'s MBF branch
  `GetMBFBounceFactor`.
- `p_mobj.cpp`: `AActor::FloorBounceMissile`'s MBF branch takes `GetMBFBounceFactor`.
- `p_enemy.cpp`: `P_Move`'s four jump checks take `CanJump`.
- `thingdef/thingdef_codeptr.cpp`: `MBF21_ChangeFlags` sends a changed translation.

## Tests

- `computation/*_compute_test.cpp`.
- `fuactl scenarios mbfsmartmove` (`tools/fuactl/scenarios/mbfsmartmove.mjs`): a walker chases the player down a corridor
  of hurting strips or of tagged lifts, flagged, plain, and plain on a level with the compat flag. `fua_dev_smartmove`
  must count turns for the flagged and compat walkers, none for the plain ones, offline and on a server (the legacy
  netcode and snapshots), whose clients must then hold the dead walker where the server does.
- `fuactl scenarios mbfdehflags` (`tools/fuactl/scenarios/mbfdehflags.mjs`): two missiles a script drops, given
  `BOUNCES` by `A_AddFlags`, must rebound to MBF's factor squared of their drop (plain and FLOAT with DROPOFF). The
  colour bits must give the standard translation and read back, and MISSILE added after BOUNCES must make the bounce
  classic. Checked offline and on a server and its clients, the legacy netcode and snapshots.
