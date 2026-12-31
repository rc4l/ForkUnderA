# lead: a player a tic on

Covers: src/zandronum/src/features/net-snapshot/lead.h, src/zandronum/src/features/net-snapshot/lead.cpp, src/zandronum/src/features/net-snapshot/computation/lead_compute.h, src/zandronum/src/features/net-snapshot/computation/lead_compute.cpp, src/zandronum/src/features/net-snapshot/computation/lead_compute_test.cpp

## Responsibility

Where a player stands a tic after their newest record, guessed from that record. From level 2 a client
draws every remote player there ([The players' played
tic](ghostactor.md#the-players-played-tic)), as legacy's pawn moves on by the velocity its command
set within the tic the command is played, and the server rewinds a shot's targets there, so a hit
counts where a player was drawn ([design.md](design.md), A18). Below level 2 a client draws the one
player it watches so, and the server guesses nobody, as no rewind reads it. Below level 3 the guess also
places every other player's hidden copy, on the share of the next step their mirror will be drawn
to by the tic's end (`ComputeLeadShare`). Each record gives a second place, two tics on from it, for
a client to draw them at while the next record is late.

Both sides run `LeadPlayer` and note its place in their history under the tic after the record's
(`ComputePastNote`): the server as it captures the tic (`snap_NotePast`), a client as it applies the
snapshot (`SetLeadLookup`). They come to one place because nothing goes into it but
- the record as the wire rounds it: place, velocity, crouch and corpse bit, with the height both
  give a stander, their floor's;
- what both hold the same of the player: radius, standing height, the class's step height, and the
  noclip cheats, of which every client is told. A flag no player's record carries is left out;
- the map.

## The guess

- **No speed, or still.** A player with no velocity is left on their record. One with speed whose
  record hasn't moved for two tics in a row (`SNAP_LEAD_STILL`) is too: a time freeze, or a server
  that ran no command for them. Both sides count it from the records, a lost one between two of the
  same place counted as another of it.
- **The way.** The lines the box sweeps are checked a unit at a time. A line stops them as
  `PIT_CheckLine` and `P_TryMove` have it for a player: one-sided, blocking players, too low, or a
  step past the class's. Where it does they go on along x or y alone, which slides them along a
  wall; one at an angle is gone along in steps of a unit. The box is a unit less in radius, since a
  rounded place can be in a wall by half of one, and a line it touches as it sets off is let by.
  Polyobjects' lines count. Other players, monsters and things don't.
- **The height** moves by the vertical speed, up steps taken, and is kept between the floor and the
  ceiling there. Falling is exact, as the engine moves a body before gravity changes its speed. One
  standing on a slope keeps to it.
- **One hung by reversed gravity** is guessed with their heights turned over (`SnapLeadTold::hang`,
  `ComputeStandTurn`), so that they fall up to their ceiling, keep to a sloped one and stand on it
  by the rules above. Lines are met the right way up, by `ComputeLeadPasses`.
- **The second tic** is the same guess over again, from where the first came to and at the record's
  velocity still, so a wall or a floor stops it the same. There is none for a corpse, for one left
  on their record or whose record hasn't moved since the last, nor for one a teleport has just
  brought (`ComputePastNote`): the second place is the first's, so a late record has nobody run on
  who may be dead, frozen or standing.

## Limits

- **A moving door or lift.** A client's movers run a tic or two ahead of the record, so where one
  opens or shuts the way, or carries the player, the two sides can guess apart while it moves.
- A script that changes a line's flags reaches a client a tic or so after the server has it.
- With `cl_buffercommands` off, a client draws players by the smoothing instead, so the tic a command
  tells is the nearest along the guesses to where they were drawn.
- A player held by another body, not a wall, is guessed into it for two tics at most.
- One sliding to a stop is drawn back by half a unit at most, some four times, as the wire rounds
  their place to a unit while their speed runs out.

## API

- `LeadHang`: how tall a player's record has them where they hang, which the caller puts in the
  record told, with its height turned over; 0 for any other.
- `LeadPlayer`: both guesses over the map, noting the record in the player's `SnapLeadStill`. The
  body passed gives its size, and is put back as it was.
- `FindBoxPlanes`: the floor and ceiling a body's box finds at a place, and their planes; the
  missile stops and a stander's floor read it too (`ghostactor.cpp`).

The arithmetic (`computation/lead_compute.h`), over a `SnapLeadTold`, the record, into a
`SnapLeadPlace`:
- `ComputeLeadReset`, `ComputeLeadRests`: no records seen, and one noted, a tic's later part in
  place of its first, with whether the player is left on it.
- `ComputeLeadStays`, `ComputeLeadFree`: the guess on the record, and by the velocity with nothing
  in the way.
- `ComputeLeadGoesOn`, `ComputeLeadAhead`: whether the player of the record last noted has a second
  tic, and that tic, by the guess given.
- `ComputeLeadHeight`: a player's height by the record's crouch, a corpse's a quarter.
- `ComputeLeadLoose`: how far off that may be, by half of one of the crouch's steps, which moves the
  top of one who hangs.
- `ComputeLeadSteps`, `ComputeLeadAlong`, `ComputeLeadWalk`: the steps a way is checked in, a
  `SNAP_LEAD_STEPS` (128) at most, a place some of them on, and the way, along a wall where one
  stops it.
- `ComputeLeadPasses`: whether a body goes through an opening, and the step it takes up; a reversed
  one the other way up.
- `ComputeLeadOnSlope`, `ComputeLeadLands`: whether the floor at the guess is the slope the record
  stood on, and the height come to there.
- `ComputeLeadShare`: how much of the next step a smoothed player is drawn on by a tic's end, by when
  their last step's fold lands (`ComputeSmoothLands`): none before it has, all a tic after.

## Callers

`capture.cpp`'s `snap_NotePast` and `ghostactor.cpp`'s `ghost_LeadRecord`, by the hook
`entities.cpp` calls (`SetLeadLookup`); a replay and the fuzzer clear it, and note the velocity
alone.

## Tests

- `computation/lead_compute_test.cpp`: when a player is left on their record, a tic told twice and
  one lost; the velocity alone; the second tic and who has none; the crouch and the corpse; the
  way's steps, which end at the velocity exactly, a wall met partway, slid along, and a corner;
  openings too low, too high and stepped up to, and reversed; and the height off a ledge, onto a
  floor, under a ceiling and down a slope, and hung from a ceiling; a crouch's step; and the next
  step's share.
- `tools/fuactl/scenarios/unlaggedhit.mjs`: every shot's target within 2 units of where the
  shooter's screen had them, its wall config's run into a wall and back, its turns config's stopping
  and turning square, on a jittered link too, where some are drawn by the second tic. Its hung
  config's are hung from the ceiling.
- `tools/fuactl/scenarios/netfastplayer.mjs`: nobody drawn in a wall they run at.
- `tools/fuactl/scenarios/netpawnfollow.mjs`: how far behind the newest snapshot a run is drawn, and
  where a script reads them.
- `tools/fuactl/scenarios/nethungon.mjs`: a thing a client's script hangs on a runner, a walker and
  a missile stays on what is drawn, at every level.
- `tools/fuactl/scenarios/netleavehold.mjs`: its running config, a leave
  ending where they were told.
