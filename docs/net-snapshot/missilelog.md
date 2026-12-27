# missilelog: the players' missiles, for a lane

Covers: src/zandronum/src/features/net-snapshot/missilelog.h, src/zandronum/src/features/net-snapshot/missilelog.cpp, src/zandronum/src/features/net-snapshot/computation/missilelog_compute.h, src/zandronum/src/features/net-snapshot/computation/missilelog_compute.cpp, src/zandronum/src/features/net-snapshot/computation/missilelog_compute_test.cpp

## Responsibility

`fua_missile_report`, by which a lane sets a server's missiles beside what the shooter's screen
showed and what every client drew. It changes nothing in the game, and nothing is kept until
`fua_missile_report reset`, which starts it over.

## The report

Each part is one line of JSON.
- `shots`, on a server: each missile a player fired, by its net id, class, muzzle and velocity, the
  tic it was fired in and the client tic of the command that fired it. With it the tic its shooter
  drew each other player on, its place as each of the next `SNAP_MISSILE_PLACES` (24) tics began,
  and where and in which tic it exploded and at which player, -1 for none. `cut` counts the commands
  that fired one and told of a tic further back than the server allows.
- `tics`, on a server: each tic's players as it began, before its commands ran, which is the tic a
  snapshot calls by the same number. `tics 1` prints player 1's alone.
- `drawn`, on a client: each mirror of a missile, the client tic it was first drawn in and the place
  its first frame drew it at, its place in each of its first 24 tics with the server's tic it was
  drawn on, its last alive and first dead, and `furthest`, the place furthest from that first one
  that any frame drew it at, which can be past its tics' own places.
- `commands`, on a client: each move command's client tic, how many tics before it the last frame
  was drawn, and where that frame showed every other player. A shot's `command` finds its own.

At most `SNAP_MISSILES_KEPT` (256) missiles and `SNAP_MISSILE_TICS` (1400) tics and commands are
kept.

## API

- `MissileLogOn`: whether a reset has started the log.
- `NoteMissileFired`: a missile at its muzzle, before it is tried there; only a server's, by a
  player.
- `NoteMissileEnded`: one exploding, at an actor or none.
- `NoteMissileCut`: a command held to its shooter's ping ([missilerun.md](missilerun.md)), for `cut`.
- `NoteMissileTic`: a server's tic beginning.
- `NoteMissileCommand`: a client's command, once `DrawnTics` has taken its last frame.
- `NoteMissileDrawn`: a client's mirror, a frame at a time, on the newest record's game tic and
  its age past it, or less what the pose is short of it, which `shots` counts by too.

The arithmetic (`computation/missilelog_compute.h`), over a `SnapMissileLog`:
- `ComputeMissileFired`, `ComputeMissileFlew`, `ComputeMissileEnded`: a shot added, its place a tic
  on, and its end, which is the newest flying one's of its id, as ids are used again.
- `ComputeMissileDrawn`: a mirror's frame, the last of a tic kept. A mirror is the actor itself, by
  its `rcSerial`, or by its body till its first frame gives it one (`SnapMissileMirror`), so one the
  far cull skips for a tic is still the same and one remade isn't.
- `ComputeMissileShotsJson`, `ComputeMissileTicsJson`, `ComputeMissileDrawnJson`,
  `ComputeMissileCommandsJson`: the four parts.

## Callers

`P_CheckMissileSpawn` and `P_ExplodeMissile` (`p_mobj.cpp`), a cut run (`missilerun.cpp`), `UNLAGGED_Tick` (`unlagged.cpp`),
`clientcommand_CreateMoveCommand` (`cl_commands.cpp`) and `GhostFrame` (`ghostactor.cpp`).

## Tests

- `computation/missilelog_compute_test.cpp`: which shot an end is of, which missile a frame is of,
  what is kept and where it stops, and the four parts' JSON.
- `tools/fuactl/scenarios/unlaggedmissile.mjs`: reads all four.
