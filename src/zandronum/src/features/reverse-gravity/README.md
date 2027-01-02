# Reverse gravity

`+REVERSEGRAVITY` turns an actor's gravity upside down: it falls up, lands on the ceiling and walks on it with the
movement it has on floors, mirrored top to bottom, and is drawn turned over, hanging from its top.
`+REVERSEGRAVITYKEEPSPRITE` keeps the mod's own frames instead of the half-turn. DECORATE's `A_ChangeFlag` and ACS's
`SetActorFlag` turn it on and off; nothing else is new for modders.

- **One gate.** `Reversed(mo)` is the flag on a player pawn that uses Doom movement and is not spectating
  (`ComputeReversed`). Monsters, items, missiles and Quake movement ignore the flag for now; later work loosens only
  this gate.
- **The mirror rule.** For a reversed actor its ground is its ceiling (it rests at `ceilingz - height`), its head plane
  is the floor, it falls upward, and every height measured up from its feet (eye, step, smooth step, fake floor
  triggers) is measured down from its top. The engine hooks choose the plane (`ComputeGroundOf`, `ComputeHeadOf`) and
  the sign; the arithmetic is the `Compute*` helpers', often by working in **ground space**, where z is negated so a
  reversed actor's ground is the higher plane, as a floor is. A ceiling plane's ground-space height is its real
  `ZatPoint` negated (`ComputeGroundZ`), not a turned-over plane's, which can round a raw unit apart.
- **Gravity and landing.** `P_ZMovement` applies gravity until the top meets the ceiling (`ComputeGravityVelZ`, the
  doubled first tic off a ledge taken from the old ceiling, which `AActor::Tick` now passes beside the old floor).
  Meeting the ceiling is the landing (`P_LandOnGround`, shared with the floor's: the squat, `*land`, jump tics,
  `+SMASHABLE`, `Crash`, the ceiling plane's spring pad, no splash), meeting the floor is a head bump. A
  `SpringPadZone` marks its sector's ceiling as well as its floor, and only a reversed player reads the ceiling's.
- **Grip.** On a ceiling, friction comes only from the ceiling's TERRAIN friction, or a solid 3D floor's
  underside's, each asked of its sector (`P_TakeCeilingFriction`); a sector's `Sector_SetFriction` stays on its floor.
  Footsteps and landings take the ground's terrain from `P_GetThingPlaneType`, `P_GetThingFloorType` made to read
  either plane.
- **Standing under actors.** `P_TestMobjZ` counts a box touching a thing with the face it stands against as on it
  and one touching it with its head as clear (`ComputeClearOfThing`), so a reversed player under a thing's underside
  stands there each tic instead of passing it every other tic.
- **Slopes.** `P_CheckSlopeWalk` runs in ground space, the plane it glues to returned as the real plane.
  `P_LineOpening`'s [RH] fudge, which lets an actor crossing from a slope onto a plane it nearly meets stand on its own
  side's, is `ComputeOpeningSide`, and a reversed actor takes it on ceilings: without it, leaving a ceiling slope hung
  it a hair off the flat ceiling for a tic, a tic with no friction.
- **Floor hazards need the floor.** A reversed player on its ceiling takes no floor damage and falls into no death
  pit, but still finds the sector's secret (`ComputeSpecialReach`).
- **The sprite.** The game copy carries `halfTurned` (`ComputeHalfTurned`): the sprite's frame is picked from the
  other side (`ComputeHalfTurnViewAngle`), turned half a turn, hung from the actor's top (`ComputeHalfTurnEdges`),
  clipped against its ceiling in ground space (`ComputeGroundEdges`), and its shadow falls on the ceiling. A model
  or voxel rolls half a turn about its facing at mid-height (`ModelPose::halfTurn`). The icon over a player's head
  (`AFloatyIcon`) hangs under a reversed one's (`SpawnRise`).
- **Shots and spawns.** For a reversed caller a height given from its feet is measured down from its top, and a
  spawned box hangs with its top there (`ComputeSpawnRise`, `ComputeSpawnZ`, `ComputeSpawnClampZ`). Its body is
  rolled half a turn about its facing, so vertical speeds and pitches always turn over and side offsets, side speeds
  and turns from its facing swap sides, its right being the world's left (`ComputeBodyAxis`,
  `ComputeSpawnItemExFrame`); absolute angles and absolute x and y stay the world's. DECORATE reads its `pitch` in
  that frame, turned over, and `A_SetPitch` and a block's `pitch =` take it so (`BodyPitch`, `BodyTurn`), as upright
  smoke and recoil expect. `A_ChangeVelocity`'s side and vertical speeds turn over too when given relative
  (`ComputeChangeVelocityFrame`), and `Vel3DFromAngle` and `PitchFromVel` take and give the pitch in that frame. What
  already works in world terms (`A_ChangeVelocity` without `CVF_RELATIVE`, `A_Warp`, `AddZ`, `SetZ`, ACS, its pitch
  included, a script's thrust) is left alone, and the built-in Heretic, Hexen and Strife weapons mirror only the
  height. Sight leaves from its eye (`SightZ`), a quarter of its height above the bottom of its box.
- **Pushes.** What throws a player off its ground throws a reversed one down: an arch-vile and a disc of repulsion
  (`GroundVelZ`), a whirlwind to its top speed (`ComputeCappedLift`), and the staff's kickback. A blast reaches a
  reversed player from the bomb's top, the end on its ground's side (`BlastZ`), so its damage, its thrust and a rocket
  jump are the upright ones turned over, and a death blow turns its kick round for a player who stood over its striker
  as its own ground has it (`ComputeFeetOver`).
- **A 3D floor it is placed at.** Which plane a solid 3D floor is to a body, when it is placed or spawned rather than
  moved, is asked of its feet in ground space (`ComputeSlabSides`), so one put exactly under a 3D floor hangs there.
- **Its body's size.** Whatever changes a reversed player's height keeps its feet, its top, where they were: a crouch,
  a morph and a death (`ComputeFeetKeptZ`, `KeepFeet`). A hit height (`HitHeight`) is counted from the feet too, so
  what it covers of the body hangs from its top (`HitZ`): for missiles, hitscans, traces, autoaim, blasts, the
  crosshair's target, a snapshot mirror's stop and the hitbox view. What is stuck to it keeps its place over its feet
  (`features/sticky`).
- **The view and controls.** While the camera is a reversed body and its player keeps `cl_fua_reversegravityview` on
  (`ComputeViewTurned`), the frame rolls half a turn, eased over ten tics (`ComputeFlipRollStep`, `FlipRoll`) and
  snapped for a new camera or view. The console player's turning, looking and strafing are negated where they are
  taken, so the ticcmd carries world moves: the server, prediction and demos run unchanged. The pitch limits turn
  over (`ComputePitchRange`), the listener hears with its head down, and the chase camera starts under the body. The
  game copy's `reversed` answers for the frame, and for turning beside a running tic.
- **Moving ceilings.** A rising ceiling carries a still reversed walker along, as `PIT_FloorDrop` has a dropping floor
  carry an upright one (`ComputeFollowsGround`); a lowering ceiling pushes it down as it pushes anything.
- **Netplay.** The flag travels as every FUA flag does, to the copy a client keeps of a player; the mirror it draws in
  that copy's place takes it from there (`TakeFrom`), or another player on the ceiling is drawn upright. A client's
  prediction glues its reversed player to its ceiling, or under the actor it hangs from, as it glues an upright one to
  its floor, and lets go when the server sends it downward (`ComputePredictLeftGround`, `GroundVelZ`). The server's
  lift flag names a moving ceiling for a reversed player (`ComputeOnMovingGround`), and other clients then put it
  there. A client holds a remote reversed actor's ceiling at its top where its box check finds the ceiling lower, and
  keeps its old floor where the box cuts into it, as it holds an upright one's floor and keeps its ceiling
  (`ComputeReversedHeldPlanes`). Unlagged raises a reversed shooter to the ceiling it stood under back then
  (`ComputeUnlaggedGroundZ`). A morph sends the flag for the new body. A server's z for a reversed player goes with the
  crouch the server had it at, and a client's body may be at another, so it is taken with the feet kept (`ServerZ`): by
  the prediction, at the crouch it saved for the tic the server answers, by `MovePlayer`, and by a snapshot client's
  hidden pawn. A snapshot mirror is smoothed by its feet (`SnapSmoothIn::hungHeight`), since its z moves as it
  crouches.

## Files

- `computation/reversegravity_compute.{h,cpp}`: the pure rules, 100% covered by `reversegravity_compute_test.cpp`.
- `reversegravity.{h,cpp}`: `Reversed` and `HalfTurned`, the fixed-point wrappers over the helpers, the flag-change
  hook, the ground's terrain, the ground's spring pad, a morph's carry-over, the feet kept through a change of height,
  a hit height's bottom, a server's z, and the view setting and its roll.

## In-engine hooks

- `actor.h`: `FUAF_REVERSEGRAVITY` (`0x00800000`) and `FUAF_REVERSEGRAVITYKEEPSPRITE` (`0x01000000`);
  `thingdef/thingdef_data.cpp`: their DECORATE names; `tools/data/flag-bits-snapshot.txt`: the new bits.
- `features/actor-flags/actorflags.cpp` (`A_ChangeFlag`, `SetActorFlag`) and `cl_main.cpp` (`FLAGSET_FUAFLAGS`):
  `FuaFlagsChanged`, which lets go of what the actor stood on.
- `p_mobj.cpp`: `P_ZMovement` (gravity, water sink, fly bob and friction, the head bump, the ceiling landing through
  `P_LandOnGround`, the smooth step), `AActor::Tick` (the old ceiling, the airborne gate, standing under an actor),
  `P_XYMovement` and `P_OldXYMovement` (the airborne test), `PlayerLandedOnThing`, `P_CheckFakeFloorTriggers`,
  `AdjustFloorClip`, `P_GetThingPlaneType` (`p_local.h`), which `P_GetThingFloorType` now calls for the floor, and
  `P_SpawnPlayerMissile`'s spawn height.
- `p_sight.cpp`: `P_CheckSight`'s eye; `d_net.cpp`: the spray's trace.
- `thingdef/thingdef_codeptr.cpp`: `A_CustomMissile`/`A_SpawnProjectile`, `A_FireCustomMissile`/`A_FireProjectile`,
  `A_CustomBulletAttack` and `A_FireBullets` (their spread, shared as `SpreadBullet`, and their missiles),
  `A_SpawnItem`, `A_SpawnItemEx`, `A_ThrowGrenade`, the `A_CheckSight` family's eye, `A_CheckLOF`, MBF21's
  `A_SpawnObject` and `A_WeaponProjectile`, and `SpawnAttackMissile`, which `A_MissileAttack`, `A_ComboAttack` and
  `A_CustomComboAttack` share; `g_doom/a_doomweaps.cpp`: `A_FireSTGrenade`'s pitch;
  `features/decorate-methods/spawns.cpp`: `SpawnMissileAngle`.
- `g_doom/a_archvile.cpp`, `g_heretic/a_ironlich.cpp`, `g_hexen/a_blastradius.cpp` and `p_interaction.cpp`'s staff
  kickback: the pushes off the ground.
- `g_shared/a_icon.cpp`: `AFloatyIcon::StandOver`, where a player's icon goes.
- `p_map.cpp`: `P_GetFriction`, `PIT_CheckThing`'s pickup reach, `P_CheckPosition` (the step reach downward and its
  blockers), `P_TestMobjZ`, `P_FakeZMovement`, `P_TryMove`, `P_OldTryMove`, both slide traversals, `P_NoWayTraverse`,
  `P_CheckSlopeWalk`; the hit height's bottom in `PIT_CheckThing`, `P_TestMobjZ`, `P_AimLineAttack` and
  `P_RadiusAttack`, with the end a blast is measured from; `P_GetFloorCeilingZ`'s 3D floors; `P_RailShootZ`, which
  `P_AimLineAttack`, `P_LineAttack` and `P_LinePickActor` now take their shot height from through
  `features/accurate-aim`'s `HitscanZ`, and `P_RailAttack`'s side offset and turns.
- `p_trace.cpp`: the hit height's bottom, in line and thick traces; `features/crosshair/crosshair.cpp`: `AttackBox`;
  `features/gamecopy/fields.h`, `gamecopy.cpp`: `attackRise`, which `features/hitboxviz` draws the attack box by.
- `p_interaction.cpp`: `AActor::Die`'s height and a death blow's turned kick; `features/sticky/sticky.cpp`: `HostZ`
  and the wire's offset.
- `p_maputl.cpp`: `P_LineOpening`'s fudge on a reversed actor's ceilings.
- `p_user.cpp`: `APlayerPawn::Tick`, its `CrouchedHeight`, and `P_CrouchMove` (the crouch keeps the top),
  `CalcJumpVelz`, `P_CalcHeight`, `P_PlayerJump`, `P_MovePlayer` and `P_DeathThink`'s `onground`, `P_FallingDamage` (the ceiling sector's
  `SECF_NOFALLINGDAMAGE`), the uncrouch's head room, swimming and flying, the falling scream, the death splat.
- `p_spec.cpp`: `P_ActorInSpecialSector`; `p_teleport.cpp`: arriving on the destination's ceiling, and line
  teleports keeping the gap to it; `g_shared/a_morph.cpp`: `CarryOver` and the flag's send both ways;
  `g_shared/a_springpad.cpp`: the zone's ceiling flag.
- `features/decorate-uzdoom/footsteps.cpp`: `MAKEFOOTSTEPS` steps on the ceiling's flat, with no splash.
- `features/gamecopy/fields.h`, `gamecopy.cpp`: `halfTurned`; `features/sprites/spritebuild.cpp`: the half-turned
  sprite; `features/sprites/modelbuild.cpp` and `computation/modelpose_compute.{h,cpp}`: the half-turned model.
- `g_game.cpp`: `G_AddViewAngle`, `G_AddViewPitch` and `G_BuildTiccmd`'s side move, through `G_TurnPlayerNow`'s
  `turned`; `r_utility.cpp`: `FlipRoll` after `R_InterpolateView`, the local view's pitch limits, the free chase
  camera's height.
- `s_sound.cpp`, `sound/i_soundinternal.h` (`SoundListener::upsideDown`) and `features/openal-sound/oalsound.cpp`
  (the listener's up vector); `p_map.cpp`: `P_AimCamera`; `p_user.cpp`: `P_PlayerThink`'s look limits;
  `thingdef/thingdef_codeptr.cpp`: `A_SetPitch`'s limits; `features/aimassist/aimassist.cpp`: its eye.
- DECORATE's own pitch: `thingdef/thingdef_expression.cpp` (`FxClassMember`'s read, turned after the exact value is
  found) and `thingdef/thingdef_codeptr.cpp` (`A_SetPitch` and `WriteNativeField`'s pitch), which keep the exact
  value as the world's pitch so a flip between the write and the read cannot leave it in the wrong frame;
  `thingdef/thingdef_codeptr.cpp`: `A_ChangeVelocity`'s relative speeds; `features/decorate-methods/actorchanges.cpp`
  (`Vel3DFromAngle`) and `queries.cpp` (`PitchFromVel`).
- `features/gamecopy/fields.h`, `gamecopy.cpp`: `reversed`; `wadsrc/static/menudef.txt`: FUA Options' entry.
- `mcp_rpc.cpp`: `view.angle` reports `viewx`, `viewy` and `listenerUpsideDown` (`S_ListenerUpsideDown`), and
  `world.actors` lists `turned` for an actor drawn turned over, for the tests.
- `p_map.cpp`: `PIT_CeilingRaise` (riding a rising ceiling); `cl_pred.cpp`: `client_predict_GetPredictedFloorZ`,
  `client_predict_SaveOnGroundStatus`, `client_predict_DoPrediction`, and `CLIENT_PREDICT_PlayerPredict`'s `ServerZ`;
  `sv_commands.cpp`: `SERVERCOMMANDS_MovePlayer`'s `PLAYER_ONLIFT`; `cl_main.cpp`: the lift's clamp, `MovePlayer`'s
  `ServerZ` and its crouch's head room, and `CLIENT_MoveThing`'s held planes; `unlagged.cpp`: the shooter's ground.
- `features/net-snapshot/ghostactor.cpp`: `ghost_TakeReversedGravity`, `ghost_HungHeight`, `ghost_PlayerHeight`, the hidden
  pawn's `ServerZ` and `ghost_ThingStop`'s hit height; `computation/smooth_compute.{h,cpp}`: `hungHeight`.
- `CMakeLists.txt`: `reversegravity.cpp`.

## Known limits

- Players with Doom movement only (see the gate).
- MBF21's `A_WeaponBulletAttack` keeps its random spread unswapped; it is symmetric, so nothing shows.
- A player's stretched step reach shifts its z downward while `P_CheckPosition` runs, so pickups it touches there see
  it shifted, as the upright stretch shows them a taller box.
- With `+REVERSEGRAVITYKEEPSPRITE` the sprite's shadow stays on the floor.
- A snapshot carries a crouch in 15 steps, so between them another player's reversed body is drawn up to 1.9 units off
  its ceiling, as an upright one's head is.

## Tests

- `computation/reversegravity_compute_test.cpp`, and `features/sprites/computation/modelpose_compute_test.cpp`'s
  half-turn.
- `fuactl scenarios reversegravity`: two courses, each stepped one tic at a time upright and reversed on the same
  course mirrored about height 0 (so a sloped ceiling's plane rounds as the floor it mirrors does). Every tic's x, y,
  speeds, height, angle and health must match and its z, vertical speed and eye mirror, heights allowed up to half a
  unit of the gap between the two maps' planes under the player.
  - Course 1 (MAP01, MAP02): running, a jump, a crouch, a 24-unit step, ice, a drop, a low ceiling bumped, a
    downhill slope. Then a savegame keeps the flip, a walk on the ceiling plays the ceiling flat's step, and turning
    it back drops the player to its floor.
  - Course 2 (MAP03, MAP04), with god mode off and falling damage on: a solid actor stepped onto (hung from the
    ceiling on the mirror), an icy 3D floor (its underside on the mirror), a teleport, a spring pad left through a
    teleport keeping height, a fall that hurts and one into a `nofallingdamage` sector. Then, in a closed room, the
    reversed player on its ceiling finds the secret and takes none of the floor's damage, `morphme` there and back
    keeps the flip, and turned back it falls to the floor, which hurts.
  - It fails on a build without the ceiling fudge (course 1, tic 147), on one without the footsteps hook, on one
    without `ComputeClearOfThing` (course 2, the first tic under the bridge), and with MAP04's spring pad taken away,
    as an engine without the ceiling flag behaves (course 2, tic 147).
- `fuactl scenarios reversegravitysprite`: pawns on the floor, reversed on the ceiling and kept with
  `+REVERSEGRAVITYKEEPSPRITE`, as a four-colour picture, an eight-rotation one and a two-colour voxel, each read by
  its quarters' colours on every renderer: a reversed one is turned half over, its rotation picked from the other
  side, and hangs from the ceiling. It fails on frames drawn with every reversed pawn kept plain, which is what a
  renderer without the half-turn draws.
- `fuactl scenarios reversegravityshots`: a player fires and spawns a kit of 13 classes once upright (MAP01) and once
  reversed on the same room mirrored about height 0 (MAP02): `A_FireCustomMissile`, `A_FireProjectile`,
  `A_ThrowGrenade`, `A_WeaponProjectile`, `A_SpawnItemEx` (relative and absolute), `A_SpawnItem`, `A_SpawnObject`,
  `A_FireBullets`, `A_CustomBulletAttack` and `A_RailAttack`, with offsets, turns and pitches on exact table steps,
  and an `A_SpawnItemEx` placed by `sin(-pitch)` as weapon smoke is. Each actor must mirror its upright twin: its
  box's z, its vertical speed, and, for what leaves the half-turned body, its y, side speed and angle. A recoil of
  `A_SetPitch(pitch - 4)` and a block's `pitch = pitch + 1` must leave the reversed view's pitch the upright one's
  mirror, and a pitch no angle holds exactly (10.1), written flipped, must read back upright as -10.1 after the flip
  back. A relative `A_ChangeVelocity` and `Vel3DFromAngle` along the view must each push the reversed player off its
  ceiling as the upright one leaves its floor, with its side speed turned over, and `PitchFromVel` must then turn
  the view the mirror way (it fails on a build without that one hook). ACS `CheckSight` must see a watcher past a
  ledge both ways. It fails on an engine without these hooks (no sight from the ceiling, missiles dead in the
  ceiling, puffs elsewhere), on one reading DECORATE's pitch in the world's frame (the smoke spawn and the recoil),
  and on one taking relative pushes in the world's frame (both moves stopped by the ceiling).
- `fuactl scenarios reversegravitybody`: 20 cases, each played upright (MAP01) and reversed on the same room mirrored
  about height 0 (MAP02), must read the same once mirrored back. With a hit height of 28 and of 96: missiles, rippers
  and hitscans at heights up the body, a blast overhead, thick traces beside it, and a gunner the game aims at its
  middle. With a dart stuck 12 over the feet: a jump, a crouch, a crouch saved and loaded, and a morph to half the
  height and back. A sticky drill through a 3D floor and then a crouch, and a kill while sliding, whose corpse must
  stay on its ground and slide as far. Its controls (the plain body, a polygon hit shape, a jump, a drill) pass on an
  engine that counts hit heights and stuck offsets from the head; the others fail there.
- `fuactl scenarios reversegravitypushes`: 20 cases on the same two rooms (`tools/fuactl/src/flipcases.mjs`, the harness
  both share). Pushed by an arch-vile, a whirlwind, a disc of repulsion, a powered staff (a voodoo doll's), a rocket at
  the feet, a square and a round blast over the head, and twelve death blows each from under the feet and over the
  head; firing a grenade, `SpawnMissileAngle` level and rising, a combo attack and a drill turned 20 degrees, from
  afar and point-blank; placed exactly on a 3D floor; and on a lift with a rider stuck to them, plain and solid. An
  engine without these hooks fails all but the three controls and the drill fired from afar.
- `fuactl scenarios reversegravityhitbox`: a standing and a reversed body with a hit height under half their own, seen
  from half way up the room with the hitbox view on, on every renderer: the reversed one's attack box must take the
  standing one's rows turned over about the picture's middle.
- `fuactl scenarios reversegravityview`: a room and the same room turned half over about a line along it (MAP01,
  MAP02), walls and flats in flat colours. Reversed on the turned room's ceiling with the setting on, the player's
  frame must match the upright frame (a mean block difference of 0.00 measured, ceiling 1) and differ with it off; the
  roll must read 180, ease back in when turned on, and 0 off; the listener must hear upside down only while turned.
  A look left and down, a strafe, the chase camera and the old freelook limits (32 up, 56 down) must each mirror the
  upright room's.
- `fuactl scenarios netreversegravitybody`: a player at 100 ms, upright and then reversed, with a dart stuck to it, on
  the snapshot and the legacy netcode: crouched and stood up, morphed, walked, unmorphed and killed. The server, the
  player's own client and an observer must each hold the body on its ground and the dart where it struck all the
  while, draw it turned over only while reversed, and the player's view must stay turned through the morph.
- `fuactl scenarios netplayerlook`: an observer and a late joiner must draw a flipped player turned over, and upright
  before and after (it fails without `TakeFrom`).
- `fuactl scenarios netreversegravity`: a player stands on a waggling floor, then a NET script flips it under a ceiling
  that waggles as the floor's mirror (`WAGGLE`), with an observer, on the legacy netcode on a LAN and at 100 ms and on
  the snapshot netcode at 100 ms, the last at the scenario's low `GRAVITY` so a 100 ms replay cannot fall back to its
  ground (stock prediction loses a legacy floor at that gravity for whole swings). A script on each machine reads every
  tic whether the player is flipped and on its ground. The server must hold it there every tic, on the floor, at rest
  and riding the ceiling; the player's predicting client too, but for `FLAKE_TICS` on a moving ground, upright or
  flipped, as its stock prediction once dropped the floor for a tic. The observer and a late joiner must hold the
  flipped rider as close to its ceiling as the observer held the upright one to its floor: within `FLAKE_TICS` of
  exactly on the legacy netcode, and on the snapshot netcode, whose remote players trail a client's own movers by a tic
  or two either way, within `SLACK_TICS` (half a swing) and `SLACK_GAP` (one tic's move). It fails on the Phase 3 engine
  (every config, the server too) and with any one hook taken out: the prediction mirror (the snapshot player, 15 tics
  off), the lift flag (the observer on the legacy netcode, 30 tics on a LAN and 22 at 100 ms) and the held planes (the
  snapshot observer and late joiner, 140 and 133 tics, where 89 pass).
