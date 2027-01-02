# features/own-eye

With a tic on its own thread (`features/gameloop`), what it did is drawn from the next tic on. The aim is not: it is
read from the mouse each frame. So the player's own motion trailed their aim by one tic, about 29 ms, and a turn while
running felt like sliding.

The player's own move is over long before its tic is. Here the view takes it then, while monsters, movers and scripts
still run.

- **Nothing of the game changes**: not the order of a tic, what collides, nor what is sent. The eye is where the tic
  put the player, never a guess.
- **Where it is used**: the local player's view through their own eyes, alive, beside a tic on its own thread. Chase
  view, other cameras, demos and tics run inline are as before.
- **Waiting**: a frame that needs the eye before it is there waits `kMostEyeWaitMs` at most, and only while tics do
  give one. Otherwise the view stands still at its last end; it never goes back.
- **Resets and portals**: a teleport or a portal crossing made by the move itself goes with its eye, so no frame is
  drawn between the two sides.

## What goes with the player

Drawn at the copy's places, an aura around the player would trail the eye. These are moved with it, both ends of their
blend once a tic, so any fraction keeps them in place:

- what `A_Warp` (DECORATE) or `Warp` (ACS) puts on the player, or on something that goes with them;
- what is stuck to them (`features/sticky`);
- the dynamic lights of the player and of all those.

One whose offset turns with the player (no `WARPF_ABSOLUTEOFFSET`, `WARPF_ABSOLUTEANGLE` or `WARPF_USECALLERANGLE`, or
`STICK_Turns`) turns with the drawn view too, mouse included, each frame. One let go eases back over `kReleaseTics`.

Through a line portal a carried item is drawn on the far side from the tic the player crosses, and the tic after starts it
where its end has it by them: its own two ends then lie on two sides of the portal.

An actor a script puts beside the player with `SetActorPosition` is not known to go with them, and trails by one tic.
Use `Warp` or `fua_Stick` for those.

## A player a script places

Scripts run after the move. One placement is a jump, shown a tic later as always. Two within `kPlacedAgainTics` (a
grab, a scripted ride) hold the early eye off for `kPlacedHoldTics`, or it would show the place from before the script.

## Testing

`fua_own_eye_early 0` (diagnostic builds) draws the view from the copy, as before. Counters: `owneye/ready` (handoff to
eye), `owneye/wait`, `owneye/late` (frames drawn without it), `owneye/riders`.

`tools/fuactl/scenarios`: `owneyelag` (motion behind the aim, carried things, a carried light and the body by the eye,
each against tics inline), `netowneyelag` (the same on a client at level 3), `owneyeplaces` (lift, teleports, pins, wall,
polyobject, portal, and the game thread switched as it runs).

## In-engine hooks

- `p_user.cpp` `APlayerPawn::Tick`: `Moved`.
- `features/gameloop/loop.cpp`: `Arm` before a tic starts on its thread, `TakeBack` once it is done.
- `d_main.cpp` `D_Display`: `PrepareFrame`, after the frame's poses and before its views.
- `r_utility.cpp` `R_SetupFrameFromRecord`, `R_InterpolateView`: `ViewFor`, `TurnRiders`; `R_ResetViewInterpolation`: `KeepReset`,
  `NoteReset`; `R_AddViewCrossing`: `KeepCrossing`.
- `p_things.cpp` `P_MoveThing`, `features/acs-position` `SetActorOrigin`, `A_Warp`, ACS `Warp`: `Placed`.
- `features/warp/warp.cpp` `ThingWarp`, `features/sticky/sticky.cpp` `Place`, `MirrorPose`,
  `PlaceOnDrawnHost`: the actor's carried note.
- `actor.h` `AActor::FuaCarried`: the note, unsaved.
- `features/gamecopy`: the `carried` field, `CarriedActors`, `PoseEnds`, `MoveLight`.
- `features/hwrender/diligent/dglights.cpp` `CollectDynamicLights`: taken again once a light was moved.
