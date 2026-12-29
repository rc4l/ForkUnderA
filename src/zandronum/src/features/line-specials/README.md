# Action specials past 255

UZDoom numbers its action specials up to 301; ours stopped at 255, with byte-sized tables and fields. This feature holds the count
(`kLineSpecialCount`, 302) and the range checks every table lookup and console command goes through, and lands UZDoom's specials past
255 tier by tier (the plan's §3.4).

| Tier | Specials | State |
|---|---|---|
| 1 | 256-270: floor and ceiling variants, `Stairs_BuildDownDoom` | merged (#515) |
| 2 | 271-273 stairs sync/crush, 275/276 `Floor_Stop`/`Ceiling_Stop`, 279/280 `MoveToValueAndCrush`, 284 `Generic_CrusherDist` | merged (#520) |
| 3 | 105/106 door waits, 274 `Door_AnimatedClose`, 281/282 automap flags and style, 283 `Polyobj_StopSound` | merged (#525) |

Specials 256-270 are UZDoom's (uzdoom@62afe5f0a9), but 262, 265, 266 and 268 pass their `change` argument as the change it names,
where UZDoom passes it as the mover's silent flag. A floor raised or lowered to the ceiling and a ceiling lowered or raised to the floor
now stop UZDoom's gap short (`height`), which `Generic_Floor`/`Generic_Ceiling` target 5 also pass, as in UZDoom.

Tier 2 is UZDoom's too, with these choices:

- Stairs take UZDoom's flags (`kStairUseSpecials`, `kStairSync`, `kStairCrush`). A crush flag's first step crushes Hexen's way, as UZDoom;
  Doom's turbo stairs (speed 4, no specials) keep crushing every step as Zandronum, where UZDoom moved them to `Stairs_BuildUpDoomCrush`.
- `Floor_Stop`, `Ceiling_Stop` and `Floor_CrushStop` share `P_StopSectorMover`, which tells clients to drop the mover by its class's
  command (an animated door, run on the server alone, needs none).
- Every floor type takes its crush, as uzdoom@6f7b83faa1, so the callers that crush nothing pass -1; a crushing `Generic_Floor` crushes
  Hexen's way, as uzdoom@30e71c7c16.
- Ceilings take a crush mode, `false`/`true` still Doom's and Hexen's, slowdown UZDoom's third. A crusher slows when crushing in slowdown
  mode alone, which each ceiling crusher special picks as UZDoom's `CRUSHTYPE(arg, withslowdown)` does (`CeilingCrush`) and
  `Generic_Crusher` by both speeds 24 or under; Zandronum's rule of one unit a tic both ways is gone but for saves from before SAVEVER
  4548. The choice is saved and stays on the server, which sends the speed.
- `Floor_MoveToValueAndCrush` passes the crush its argument names, where UZDoom passes one less.

Movers follow uzdoom@4f02fc2837 (`DMover::MovePlane`, `MoveAttached`): a Doom crusher's linked sectors and 3D midtextures crush as
it does instead of stopping it (`ComputeCrushStopsMove`), its last step keeps a move that lands on its destination where it stopped
one step short, a blocked attached sector reports the crush after the plane moves, and a ceiling's last step up is put back by the
move's opposite. A client that discards an attached sector's veto (features/net-snapshot) reports no crush from it either.

The rest of the movers follow UZDoom too:

- The floor and ceiling specials take Eternity's extra arguments as UZDoom (uzdoom@7b5a77a8d8): a texture change, a crush (a rising floor
  crushing Hexen's way) and, for `Ceiling_LowerToFloor` and `Ceiling_LowerToHighestFloor`, a gap; `actionspecials.h` takes UZDoom's
  argument counts. `Ceiling_RaiseToNearest`'s change is the change it names, where UZDoom passes it as the silent flag.
- Every ceiling crusher stops its height above the floor (uzdoom@e277fbe81d): 8 for `Ceiling_CrushAndRaise`, `Ceiling_LowerAndCrush`
  and `Ceiling_CrushRaiseAndStay`, the argument for the `Dist` ones, which ours ignored for `Ceiling_LowerAndCrushDist`.
- `Plat_Stop` and `Ceiling_CrushStop` take a remove argument (uzdoom@7104b01193, `ComputeStopRemoves`): 1 holds the mover for a restart,
  2 removes it from server and clients, anything else removes it in Hexen alone. `Plat_Stop` reads it from `arg1`, the argument it
  declares, where UZDoom reads `arg3`, which a two-argument special never sets.
- `Floor_CrushStop` with tag 0 stops the line's back sector (uzdoom@069e4e9b0b); a restarted crusher counts as the line working, so
  its switch flips (uzdoom@0f0abfcc18).
- `Generic_Floor` target 4 going up stops its height under the lowest ceiling, and `Ceiling_LowerToHighestFloor` its gap over the
  highest floor (uzdoom@9229146eeb, uzdoom@c1a4dd74c4).
- Instant floors are silent but for a switch moving its own back sector, as `compat_silent_instant_floors` intends: the floor's sound
  starts once, after that test, where Zandronum started it on every floor.
- Special-driven stairs mark each step and never walk back onto one (uzdoom@63fa01205f); stair and reset heights are whole fixed_t,
  where an int wrapped past 32768 units (`m_OrgDist` saved whole since SAVEVER 4553), and so is `Ceiling_MoveToValue`'s direction.
- The donut starts over a moving pool under `compat_floormove` and takes any line with a back sector (uzdoom@54e0201204).
- Ceiling changes and `Floor_TransferNumeric` keep a sector's secret, as floor changes did.
- A stone lift (`Plat_DownWaitUpStayLip`'s floor sound) keeps the floor's sound as it bounces and waits (uzdoom@c58e98cc7f).
- An animated door's middles take each line's own top's picture, offsets and scale where they have none (uzdoom@a670e79b8a,
  `ComputeInheritPart`).
- `Sector_SetLink` may tie a sector's floor to its own ceiling or the reverse (uzdoom@9aff224891, `ComputeSelfLinkAllowed`).
- Kept as Zandronum's: `Plat_DownByValue` starts with the platform's sound, and bots may close manual doors.

Tier 3, UZDoom's again:

- `Door_WaitRaise` is Zandronum's `doorRaiseIn5Mins` (UZDoom's `doorWaitRaise`) with its wait from the special; `Door_WaitClose` is
  UZDoom's `doorWaitClose`, an open door turning into a raise door that waits at the top. The server sends the type the special asked
  for, so a client builds the same door; `doorWaitClose` is appended to `EVlDoor`, which `DoDoor` carries.
- `Door_AnimatedClose` closes an animated door standing open and opens none; a tagged `Door_Animated` now closes a waiting door too, and a
  script's manual animated door no longer needs an activator, as UZDoom.
- `Line_SetAutomapFlags` sets and clears secret, don't draw, mapped and revealed. `ML_REVEALED` takes bit 0x40000000 here (UZDoom's
  0x20000000 is MBF21's `ML_BLOCKLANDMONSTERS`) and draws a line as the computer map does. Secret, don't draw and revealed travel with
  the flags clients take whole (`kClientLineFlags`); mapped is each client's own, so the server sends it as one change
  (`SVC2_SETLINEMAPPED`) and a later joiner keeps its own.
- `Line_SetAutomapStyle` gives a line UZDoom's style (`line_t::automapstyle`, UDMF `automapstyle`, saved since SAVEVER 4549), a family of
  its own in features/net-replication (`SVC2_SETLINEAUTOMAPSTYLE`). The unexplored-secret and portal styles have no colour here yet and
  draw the line's kind.
- `Polyobj_StopSound` silences a polyobject's sequence and sends stock's `StopPolyobjSound`. A client that joins later still starts the
  sequence of a polyobject that keeps turning.

- `computation/linespecials_compute.*`: `kLineSpecialCount`, `ComputeSpecialKnown`, `ComputeSpecialFitsByte`.
- `computation/movers_compute.*`: `ComputeCrushMode`, `ComputeCrushSlowdown`, `ComputeCrusherSpeedsSlow`, `ComputeStairCrush`.
- `computation/automap_compute.*`: `AutomapLineStyle`, `ComputeAutomapStyleKnown`, `ComputeAutomapStyleDrawn`, `ComputeAutomapFlagChange`.
- `automap_wire_nettest.cpp`: the two automap commands' bytes.

## Hooks

- `p_lnspec.h`/`.cpp`: `LineSpecials` and `LineSpecialsInfo` sized by the count, `FLineSpecial::number` an int, `P_LineSpecialInfo`,
  `P_ExecuteSpecial`'s range, the specials 105, 106 and 256-284, the stair flags and the -1 crushes; `actionspecials.h` declares them.
- `p_floor.cpp`: the gap, every type's crush, `EV_BuildStairs`' flags, `P_StopSectorMover`, `EV_StopFloor`, `EV_StopCeiling`; `p_enemy.cpp`: a -1 crush.
- `p_ceiling.cpp`, `p_spec.h`: the gap, the crush mode and `m_CrushSlowdown`.
- `dsectoreffect.cpp`/`.h`: `MovePlane` and `MoveAttached` as uzdoom@4f02fc2837.
- `p_plats.cpp` (`EV_StopPlat`'s remove, the stone lift's sound), `p_linkedsectors.cpp` (self links), `p_sectors.cpp`/`r_defs.h`
  (`NextSpecialSector`'s `skipVisited`), `p_floor.cpp` (stairs, donut, the instant floor's sound, `m_OrgDist`), `p_doors.cpp` (the door's
  middles), `actionspecials.h` (argument counts), `version.h` (SAVEVER 4553).
- `p_doors.cpp`, `p_spec.h`: the door waits, `EV_SlidingDoor`'s `EADType`, and the animated door's closing lines touched for the change set.
- `doomdata.h` (`ML_REVEALED`), `r_defs.h` (`automapstyle`), `p_udmf.cpp`, `namedef.h`, `p_saveg.cpp`, `am_map.cpp` (the style's colour,
  revealed lines); `features/net-protocol/lineflags.h`, `features/net-replication` (`kLineAutomapStyle`), `sv_commands.*`, `cl_main.cpp`,
  `network_enums.h`, `protocolspec/spec.misc.txt`; `mcp_rpc.cpp` (`world.linestate`'s style and mapped bit).
- `p_spec.cpp` (map-load argument check, `P_ActivateLine`), `p_switch.cpp`, `p_mobj.cpp` (`info`), `p_map.cpp` (bumped and used things),
  `g_level.h` (MAPINFO `specialaction`), `xlat/xlat.h` (Boom translations), `p_usdf.cpp` (conversation replies),
  `features/actor-layout/mapresetstate.h` (the map reset's copy): ints and range checks where bytes wrapped a special past 255.
- `c_cmds.cpp` (`special`), `info.cpp` (`summon`'s special): a special past 255 is refused, as they send it as a byte.

## Tests

- `fuactl scenarios linespecials`: each special, run as a barrel's death special (a stop's mover started 35 tics before), leaves its
  sectors where UZDoom's do, sync stairs read mid-climb, a slowdown crusher crawling on a shootable pillar, the pillar `Generic_Floor`
  crushes losing UZDoom's health, the door waits read mid-move and an animated door closed (`--uzdoom` gives UZDoom's numbers). The
  build before ran none of tiers 2 and 3 and crushed nothing with `Generic_Floor`. Three cases hold the mover rework: a Doom crush's
  last step to 96 through a pillar, a crusher whose linked sector's ceiling meets that sector's higher floor, and `Generic_Crusher`
  16/16 slowing on a pillar, which the build before left at 88, 48 and 54. Seven more hold the sweep: the gaps of `Ceiling_LowerToFloor` and
  `Ceiling_LowerToHighestFloor`, `Ceiling_CrushAndRaise`'s 8-unit bottom, `Generic_Floor`'s 24 under the ceiling, `Ceiling_MoveToValue`
  to 40000 (the server's alone in a netgame: the legacy mover commands' 32-bit heights wrap on clients until movers ride records), a
  floor linked to its own ceiling and `Plat_Stop`'s remove letting a later raise start (a third barrel, `after`).
- `fuactl scenarios netlinespecials`: the server's logged heights are UZDoom's, and once its crushers stop each client and a late joiner
  holds the server's sectors. Below `fua_snap_nolegacy 3`, where movers don't ride records, `Ceiling_CrushStop` gives clients a stopped crusher's
  plane by the legacy command, in whole units, which the slow crusher's case allows.
- `fuactl scenarios lineautomap`, `netlineautomap`: the automap flags and style on each test line, every client's mapped changes, and a
  turning polyobject's hum on every client before `Polyobj_StopSound` and none after. The build before set nothing and kept the hum.
