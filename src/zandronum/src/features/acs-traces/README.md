# features/acs-traces

ACS line traces: ZScript's `LineTrace` and `LineTracer.Trace` on our fixed-point `Trace()`, kept in tracers
a script reads at its own pace, `fua_` functions 24050-24062. Modder
reference: [`docs/modding/acs/Line_traces.html`](../../../../../docs/modding/acs/Line_traces.html).

- `fua_LineTrace` is UZDoom's `P_LineTrace`: `ComputeLineTraceMasks` builds its actor and line masks from
  the `TRF_` flags, `ComputeLineTraceStart` its start, and `ComputeLineTraceDecision` is its
  `CheckLineTrace`. `TRF_BLOCKSELF` leaves out `MF8_BLOCKASPLAYER`, which we don't have; portal counting is
  dropped. Actors are hit at their attack extents unless `TRF_FUA_PHYSICALSIZE` asks for `TRACE_NoPassWidth`.
- A trace passes through a client's snapshot mirror (`NETFL_MIRROR`) that only draws the actor
  scripts read, its hidden legacy copy, below level 3. A mirror that stands in for its actor
  (`netsnapshot::MirrorStandsIn`, as at level 3) is the actor, and a trace hits it.
- A server's trace from a player is unlagged, as its hitscans are (`RewindScope`): `UNLAGGED_Reconcile` puts the other
  players and the planes back where its client saw them, a reconciliation blocker keeps a callback's own attack
  from rewinding again, and `UNLAGGED_Restore` ends it. `ComputeTraceRewinds` decides (a player's trace,
  no `TRF_FUA_NOUNLAGGED`, not already rewound) and `ComputeRewindViewer` picks `fua_Trace`'s player: its
  `ignore` actor, else its activator. Reconcile itself does nothing on a client, for a bot, a player with
  `cl_unlagged` off or under `sv_nounlagged`.
- A hit is turned into ACS values once (`ComputeTraceHit`): its actor as a handle, lines and sectors as
  indices plus their first ID or tag, positions cut to ACS fixed point, the texture as a name.
- `fua_Trace`'s rules stand in for `LineTracer.TraceCallback`: `ComputeRuleAction` picks the first rule
  matching a hit's kind (`ComputeHitKind`) and filter, `ComputeRuleRecord` keeps stops and records, and
  `ComputeRuleStatus` tells `Trace()` what to do, a floor or ceiling always ending the trace. `FQ_`
  filters run through the queries' `ActorFilters`, `TQ_` ones through `ComputeLineFilterMatch` and the
  hit's texture. `Trace()` ends on a floor or ceiling without calling back, so that hit is decided after
  it returns, unless the rules already saw it.
- A `TRACE_Callback` rule runs the tracer's callback, an ACS function reference, through
  `DLevelScript::RunFunctionNow`: a script started at the function's address that ends at the
  function's own return (`RunScript` ends a run on a return with no caller), reading its caller's
  tracers (`FuaTracers`). One that waits is unlinked and its hit stops the trace; no trace starts while a
  callback runs; an actor a callback removed is passed by. `ComputeCallbackAction` turns the returned
  value into an action.
- A tracer lives on its script (`DLevelScript::fua_tracers`), freed and saved with it; a script holds up
  to 16, the 17th `fua_TracerCreate` returning 0 with one warning a map. Ids come from the query ids'
  serial (`acsqueries::NextObjectId`), so a tracer's and a query's never meet.
- `fua_TracerSize` makes a tracer thick: the trace sweeps an upright cylinder of its radius and
  half-height along the centre line, and meets each actor the cylinder touches. Only actor hits change:
  walls, planes, 3D floors and the sky see the centre line. `FPathTraverse` walks the line's blocks for
  lines and every block within the radius for things (`ComputePaddedBlockRuns`, one hash so each actor is
  met once), and meets each thing's hit shape grown by a disc of the radius (`ComputePaddedSpan`, round
  corners, polygon hit shapes included). `Trace()` takes the box grown by the half-height
  (`ComputePaddedMeet`), puts an intercept back to be met further on when the centre line's z reaches the
  box later than its ground path does, and checks that an actor only the size reaches is visible from that
  point of the centre line with a nested line-only `Trace()` blocked as the trace is. `TR_HitOffset` and
  `TR_HitOffsetZ` are the box's distance from the centre line where they touch. A size of 0 is the old
  path, untouched.
- Scripts save their tracers from SAVEVER 4541, their rules from 4542, their callback from 4543 and their size and hits' offsets from 4581, as one run of ints (`ComputeFlattenTracers`) with texture
  names saved as names through the queries' `SerializeNamedRun`; a damaged run loads as no tracers.

## Hooks

- `p_acs.h`: `DLevelScript::fua_tracers`, and the callback run's `fua_tracerOwner`, `fua_entryFunction`
  and `fua_returned`.
- `p_acs.cpp`: the thirteen functions, `DLevelScript::Serialize`, `RunFunctionNow` and `IsCallableFunction`,
  and in `RunScript` the entry function's arrays and the return that ends a callback's run.
- `g_level.cpp`: `EnterLevel`, so the full-script warning shows once a map.
- `version.h`: SAVEVER 4541, 4542, 4543 and 4581.
- `p_maputl.cpp` / `p_local.h`: `FPathTraverse`'s pad radius, `AddPaddedThingIntercepts` and the padded thing intercept.
- `p_trace.cpp` / `p_trace.h`: `Trace()`'s pad radius and height, `FTraceInfo::PaddedActor` and `PadReaches`, and `FTraceResults::HitOffset`/`HitOffsetZ`.
- `features/acs-argcount`: each function's minimum argument count.
- `features/net-snapshot`: `MirrorStandsIn`, in `fua_LineTrace`'s decision and a rule tracer's.
- `unlagged.cpp`: `UNLAGGED_Reconcile`, `UNLAGGED_Restore`, `UNLAGGED_IsReconciled` and the reconciliation
  blocker, around each trace.

## Tests

- `computation/traces_compute_test.cpp`: the `TRF_` masks and `TRF_BLOCKSELF` per shooter, angles,
  direction and start offsets, the pass-or-stop decision, wall parts and textures, hits of every kind as
  ACS values, the 16-tracer and 64-hit limits, saved tracers with damaged inputs, and whose view a trace rewinds to; rule kinds, actions
  and filters, which filter fits which kind, first-match decisions, recording and aborting, planes ending
  the trace, 32 rules a tracer, and rules saved with their names and loaded from runs without them; a
  tracer's size kept, refused, cleared and saved, and hit offsets as ACS values.
- `computation/tracesize_compute_test.cpp`: the padded span of boxes and polygon shapes with round
  corners, gaps across the ground and up or down, the 3D meet (direct, beside, above, at the start, a
  falling trace met at the grown top), and the blocks a padded segment covers.
- `fuactl scenarios acstracesize`: a thick trace down a corridor of imps at 0, 20, 40 and 80 units off
  the line, each met once and in order with their offsets, the same set at 45 degrees, an imp behind a
  pillar's corner passed by and one in the open met, a floating imp met by a half-height of 48 and not 24,
  the trace ending at the centre line's wall with the same wall hits as a line, and the size kept across a
  savegame.
- `fuactl scenarios acstraces`: a wall with every `TR_` property, a `BLOCKHITSCAN` line, a step's upper and
  lower parts, a row of imps through `TRF_THRUACTORS` and `TRF_THRUSPECIES`, a solid pillar, a 3D floor,
  Boom and 3D-floor water, the sky with and without `TRF_NOSKY`, `fua_LineInfo` and `fua_SectorInfo`,
  16 tracers and one warning, another script's and a freed id, and two tracers kept across a savegame;
  then `fua_Trace` rules recording, stopping, continuing, aborting and filtering by tid, class, handle,
  line flag, special and texture, an ignored actor, `TRF_FUA_ALLLINES`, floors, the sky with and without
  `TRF_NOSKY`, refused rules and the 32-rule cap, and a tracer's rules kept across the savegame.
  Callbacks from `fixtures/acstraces/tracecb.bcs` (compiled by zt-bcc, loaded as a library): a piercing
  shot reading each hit, a context naming the action, an invalid action, a callback that waits (written as
  assembly, since zt-bcc refuses `Delay` in a function), a refused nested trace, a cleared callback, one
  removing an actor ahead, and one kept across the savegame. It fails on a build without the functions,
  with the tracers' `SerializeScript` taken out, and with the rules or the callback left out of the save.
- `fuactl scenarios netacstraces`: every step before that savegame, the rules' and the first callbacks'
  too (`tracecb.bcs`' CLIENTSIDE copies 1030 and 1032), as CLIENTSIDE copies on the player's client, an
  observer and a late joiner, then on the server, each tracing its own copy of the map and its actors
  with its own tracer ids; the callback that removes an imp runs last, on every machine. The server runs
  the snapshot netcode at `fua_snap_nolegacy 2`.
- `fuactl scenarios netacsunlagged`: the first player's client runs `fixtures/acsunlagged/unlagged.bcs`' NET
  script, three traces at where the second player stands now: at 200 ms a strafing target dodges the
  rewound one alone, as the shooter saw it elsewhere, while `TRF_FUA_NOUNLAGGED` and a MapSpot's trace hit
  it; standing still, it is hit by all three. It fails on a build without the rewind and with
  `sv_nounlagged 1`.
