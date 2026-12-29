# Sub-tic frame durations

A DECORATE frame can last a fraction of a tic: `TNT1 A 0.5`, or `TNT1 A fua_Seconds(0.1)` in seconds. The game stays at 35 tics a
second; each actor and weapon layer keeps a carry, how far its last frame ran into the time of the next, so a chain of frames
keeps its exact time. A frame whose time is already spent when it is entered is passed through in the same tic, as a 0-tic frame
is, and its code pointer runs. A frame with whole tics and no carry takes the old path, so mods that do not use the feature run
exactly as before.

- `computation/subtic_compute.*`: the timing formula (`ComputeFrameTics`), parsing (`ComputeDurationFromTics`,
  `ComputeDurationFromSeconds`), Fast and Slow on a fractional frame, and the weapon ready window's masks.
- `computation/told_compute.*`: which told values a client takes per phase (`ComputeTakeTold`), and the per-phase marks of a
  frame's set (`ComputeFrameSetAfter`) and of a told one a client's own set replaces (`ComputeToldAfterOwnSet`).
- `subtic.*`: the glue. An actor's timing (carry, phase, run and its own speeds) lives in a table keyed by the actor, flagged by
  `OF_FuaSubTicCarry`, so the actor grows by nothing. A weapon layer's is `pspdef_t::ticCarry`, `phase` and `runLength`.

A code pointer that jumps (A_Jump, A_ReFire) leaves its frame at once, so the next frame starts where the jumping one started:
a frame's carry is kept only once its code pointer ran without jumping.

Phases: each actor and weapon layer keeps the phase of the last known label it entered (Ready, Fire, AltFire, Hold, AltHold, Select, ...,
a dotted label taking its first part), carried into frames no known label names. A layer started by another layer's code
pointer, such as a Fire's flash, takes that layer's phase. A frame under several labels (DoomImp's `Melee:` `Missile:`) takes the
first of their phases, in phase order, whose speed is not 1 when it is entered (`ComputeDecidingPhase`). `sv_fua_weaponanimspeed` (server, 0.05 to 20, default 1) speeds up
every weapon's Fire, AltFire, Hold and AltHold frames: 2 halves their time. `computation/phase_compute.*` holds the label
lookup; the table of each class's labelled frames, factors and minimums is made at first use and kept on `FActorInfo::FuaPhases`.

Speeds: `fua_AnimSpeed "Missile", 2` plays a class's Missile frames at twice the speed (`"*"` for every phase; a phase's own line
beats `"*"`), inherited. On a weapon it speeds that weapon's layers. `fua_AnimPhase "Charge", "Missile"` makes a label of the
class's own set a phase; a label no line names keeps the phase before it. `A_fua_SetAnimSpeed("See", 2[, ptr[, weapon]])` sets one
actor's own speed (1 clears it), multiplied with its class's; a player's own speeds also reach its weapon's layers, and with a
weapon class the speed is that weapon's in the actor's inventory, reaching only its layers. ACS sets and reads the same with
`fua_SetAnimSpeed(phase, speed [, id [, weapon]])` (24120) and `fua_GetAnimSpeed(phase [, id [, weapon]])`
(24121), the id a tid or an actor reference; the server's speeds and minimums, a script's or a frame's, reach every client with the actor's props set (the wire, below), and a client's script sets only
actors it spawned itself (`ScriptSetRefused`, `ComputeAnimSetRefused`), its own player and weapons included. A `fua_NoScale` frame
keeps its time under every speed. An actor whose class has speeds takes the sub-tic path for every frame, so its phase is
tracked from spawn.

Minimum runs: a speed factor never makes a run shorter than its minimum, so a weapon is never fired more than once a tic by a
speed alone. A run is a phase's frames from the frame its label points at up to the next labelled frame, the chain's end, a
forever frame or 256 frames (`ComputeRunLength`, kept with the phase table). The minimum is one tic, or what the class or an
ancestor sets with `fua_MinAnimTics "Fire", 4` (a phase, or `"*"` for every phase; a phase's own line beats `"*"`). It only
holds a factor back (`ComputeMinTicsFactor`), never past 1, so a run its author wrote shorter than the minimum keeps its time.
`A_fua_SetMinAnimTics("Select", 0[, ptr[, weapon]])` and ACS `fua_SetMinAnimTics` (24122, read with `fua_GetMinAnimTics`, 24123)
set one actor's or held weapon's own minimum in place of its class's (negative clears it); a weapon's layers take the weapon's own,
then the pawn's, then the class's (`ComputeEffectiveMinTics`). A minimum under 1 tic lets a speed run a phase's code pointers
several times a tic, which the modder pages warn about.

Rules: durations are 16.16 fixed point, rounded to 1/65536 tic. A positive frame lasts at least 1/64 tic, so a loop of tiny
frames runs at most 64 times a tic. `-1` is forever; other negative durations are load errors. DEHACKED stays whole tics.

The ready window: a weapon frame that was authored to rest but was passed through puts its `A_WeaponReady` flags into
`player_t::fua_tickReadyBits`, which the fire, switch and button checks see for that tic only. A jump in the same tic no longer
erases them, and a busy frame that follows does not keep them.

Frames between tics: each weapon layer keeps the frames it entered in the tic (`pspdef_t::timeline`, not saved), each with the
time the frames before it took (`ComputeTimelinePush`). The frame drawn at a fraction of the tic is the last one started by then
(`ComputeTimelineShown`), so frames passed through show for their own time before the frame the layer rests on; whole-tic frames
draw as before. A slowed run holds whole tics, as a frame cannot be held for its exact time without knowing the next tic.
`cl_fua_subtic_frames 0` draws the resting frame throughout. Positions keep their own easing.

Hooks:
- `info.h`: `FState::TicFrac`, `FState::NoScale`, `FActorInfo::FuaPhases` and `FActorInfo::FuaAnimLines`; `FState::IsTimed`
  (a fraction of a tic counts as a stay) and `FState::IsTimedWhole` (only whole tics do, as a fraction may be passed by the carry).
- `thingdef/thingdef_properties.cpp`: `fua_AnimSpeed`, `fua_AnimPhase` and `fua_MinAnimTics`.
- `thingdef/thingdef_states.cpp`: decimal durations, `fua_Seconds(...)` and `fua_NoScale`.
- `thingdef/thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt`: `A_fua_SetAnimSpeed` and `A_fua_SetMinAnimTics`.
- `p_acs.cpp`, `features/acs-argcount`: `fua_SetAnimSpeed`, `fua_GetAnimSpeed`, `fua_SetMinAnimTics` and `fua_GetMinAnimTics`; a client's set asks `ScriptSetRefused` first.
- `d_dehacked.cpp`: a DEHACKED `Duration` clears the fraction.
- `p_mobj.cpp`: `AActor::SetState` (and its `NotePassed` of each frame it enters, for a `PassedReport`), the spawn frame in `P_SpawnMobj`, `AActor::Destroy` and `AActor::Serialize` (from save 4584:
  carry, phase, run, own speeds and own minimums).
- `p_pspr.cpp`: `P_SetPsprite` (carry, phase, factor, each frame entered onto the timeline), `P_MovePsprites` (the ready window,
  clearing the timelines), `P_BringUpWeapon` (a raised weapon's layers start without a carry) and the layer's save (from 4584).
- `p_pspr.h`: `pspdef_t::ticCarry`, `pspdef_t::phase`, `pspdef_t::runLength` and `pspdef_t::timeline`.
- `features/sprites/pspritebuild.cpp`: `BuildLayers` draws each layer as `ShownLayer` gives it at the frame's fraction.
- `features/draw2d/record.cpp`: `fua_2d_list PREFIX` lists the draws whose texture starts with PREFIX, for the frames scenario.
- `dobjtype.cpp`, `p_states.cpp`: the class's lines and table are freed with it, and the table when its labels are made again.
- `d_player.h`, `p_user.cpp`: the ready window's player fields.
- `dobject.h`: `OF_FuaSubTicCarry`, a runtime bit that is neither saved nor sent.
- `features/net-snapshot/ghostactor.cpp`: a mirror's ring takes the frames `SetState` reported (`ms_PushChain`, `ms_RunBetween`);
  the checks that predict a set (`ms_RunsAhead`, `ms_DrawReaches`, `ms_DrawLands`, `ms_LandsOn`) walk the frames by real time at
  the actor's speeds (`FrameWalk`, `ComputeWalkStep`), from its carry, from none after a spawn, or as far as one tic can pass where
  the carry is not known; the rest use `IsTimed`; a seed's or hard set's carry starts from none; a run-once check knows an entry's
  place in its tic (`g_enteredPlace`; the state a record rests in has none, `ComputeMsEntryPlace`), and `ms_RunBetween` dates frames by exact durations (`ComputeEntryTicsBack`); a new mirror's
  spawn stay counts 16.16 time at its speeds (`ActorStateRaw`); an actor's last frames to its Stop (`MsLastOps`, and
  `capture.cpp`'s `SnapLastOps`) are met on the tics `FrameWalk::Rests` gives, and a way through a tic stops at a fraction
  (`MsWayOps`). `capture.cpp`: `SnapLastOps::instant` counts any frame a tic can pass at the actor's speeds; `snap_ChainReaches` walks as far as one tic can
  pass; `PSpriteStay` times a layer's frame at its speeds (`LayerStateFactor`, `ComputeScaledStay`) and keeps a fraction's
  first tic (`ComputeTimedStay`). `features/client-setup/clientsetup.cpp`: a walk's frame is timed by `IsTimed`.
- The snapshot wire (v54, `features/net-snapshot/computation/subticwire_compute`): `capture.cpp`'s `snap_CaptureActor` gives a
  record its actor's phase and carry (`ActorTimingNow`, `SNAPGRP_SUBTIC`), and `snap_PropsOf` its own speeds and minimums and a pawn's held weapons' as a props
  set's timing values, each block marking the phases a frame set (`ActorFrameSet`) and the ready and pending weapons first
  (`snap_TimingOf`, `PropTimingBytes`, which `clienttrack.cpp`'s `snapcl_WriteProps` sends);
  `ghostactor.cpp`'s `ghost_TakeTiming` puts told values on the mirror, the player's pawn and its weapons (`SetServerTiming`,
  past `ScriptSetRefused`), keeping a phase the client's own frame set, `ghost_RetakePlayerTiming` puts them on again when the
  player's pawn or held weapons change, and `ghost_TakeToldSubTic` a record's phase and carry where a set enters its state (`SetActorPhase`,
  `SetActorCarry`).

Scenarios: `tools/fuactl/scenarios/subtictiming.mjs` (exact frame counts),
`subticweapon.mjs` (shots at four speeds, the minimum runs and an author's half-tic loop) and `subticphase.mjs` (class and own
speeds per phase, a custom label, `fua_NoScale`, the ACS functions by tid and handle, and an actor's minimum),
`subticmonsters.mjs` (DoomImps walking, attacking, in pain and dying at their speeds), `subticplayer.mjs` (a player class's and
a player's own speeds on its body), `subticweapons.mjs` (stock Pistol and Shotgun: a speed on one held weapon, the player's,
and a subclass's, and a Select minimum ACS lowers), `subticsave.mjs` (own speeds and minimums on a player, two weapons and
an imp read back after a savegame, and the loaded Shotgun fires and rises at them), `subticready.mjs` (a ready frame passed
through fires on its tic past a jump, by fraction and by speed, and a busy frame after one holds fire), `subticspawn.mjs`
(frames passed in one tic spawn at their own offsets, on a stock spawner's tic) and `subticcompat.mjs` (stock monsters and
weapons run tic for tic like a reference build named by `FUACTL_REFERENCE_ENGINE`; skipped without one) and `subticframes.mjs`
(one held tic drawn at five fractions shows half-tic, sped-up and quarter-tic frames each for its share, and whole-tic frames
as before; a renderer change, so run on Vulkan, OpenGL, Direct3D 11 and Direct3D 12). Netplay, at `fua_snap_nolegacy` 3:
`netsubtic.mjs` (each client's mirrors, by `fua_snap_debug_jumplog`, enter a 0.75-tic chain's, a chain the server's ACS
plays at 0.8's and a chain its class plays at 2's frames on the server's tics, run 0.25-, 0.5- and 0.75-tic loops' laps on the server's tics, a late joiner's too, and
move on from a first frame under a tic, each beside a whole-tic twin; and a CLIENTSIDE set is refused on what the server sends)
and `netsubticweapon.mjs` (the player's own client and an observer show a fractional, a server-sped, a speed-flipping (twice, one with a server-set Ready) and a
class-sped weapon's fire frames as often as the server does), both failing on a build without the snapshot fields, and
`netsubticcost.mjs` (20 hunting imps send no phase, carry or timing value until the server's ACS speeds a phase they are not in,
which then grows the stream at most 1.25x with the fields at most 5% of it; it measured 1.44x when any speed sent every APPEAR), and
`netsubticsets.mjs` (each client reads a monster's See its own frame set and a Melee the server's ACS set, at the start and back
in a hub's map, the player's client a gun given in the tic its speed was set and on a respawned body, and each client makes a
spawned actor's marker from a last frame under a tic as from its whole-tic twin; it fails on a build that sent only a script's
values, kept no per-phase marks in a save and counted whole tics to a dead end), and
`netsubticlast.mjs` (`netlastframes.mjs`'s judge on last frames that a class speed or their fractions fit in one tic, with a
jump, without and removed; it fails on a build that counts whole tics to the Stop). `netsubticweapon.mjs`'s `rflip` lane is a
flipping weapon whose Ready the server's ACS sets, so the server tells its frame-set Fire too. Modder pages:
`docs/modding/decorate/Frame_timing.html` and `docs/modding/acs/Animation_speed.html`.
