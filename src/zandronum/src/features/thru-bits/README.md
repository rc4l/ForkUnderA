# features/thru-bits

UZDoom's `ThruBits` pass-through groups, `+ALLOWTHRUBITS` and `+ALLOWTHRUFLAGS`, from uzdoom@62afe5f0a9
`p_map.cpp`. Modder reference: [`docs/modding/decorate/ThruBits.html`](../../../../../docs/modding/decorate/ThruBits.html).

- `ComputeThruBitsPass` is UZDoom's pair test: a shared bit and `ALLOWTHRUBITS` on either actor. `ActorsPass`
  (`thrubits.h`) asks it in `P_TeleportMove`, `PIT_CheckThing` and `P_TestMobjZ`, beside each one's `THRUACTORS`
  check, and in chase-trim's `Solid`, so a remembered blocker the walker now passes is forgotten.
- **Cost.** `ThruBits` sits in the actor's cold fields (`features/actor-layout`). `ActorsPass` reads the other
  actor's bits and flags only when the mover has bits, so a game without them reads nothing new per actor walked;
  the mover's own word is one line for the whole walk.
- `ComputePuffThru` and `ComputePuffPasses` are UZDoom's `P_LineAttack` and `P_RailAttack` puff rules, read from the
  puff class's defaults where UZDoom spawns a puff for them; `AActor::SpeciesOfType` gives the puff's species without
  caching it into the defaults. `P_LinePickActor` passes nothing by them, as in UZDoom. A rail's `MTHRUSPECIES`
  stays Zandronum's, honoured without `ALLOWTHRUFLAGS`, where UZDoom's rails drop it.
- ACS reaches the field as `APROP_FUA_ThruBits` (56). A change goes to clients through `SetThingProperty`,
  and `SERVER_UpdateActorProperties` sends one that differs from the class's to a joining client, since clients
  collide their own pawn and missiles. At snapshot level 3 the snapshot carries the actor instead,
  its groups in its property set (`SNAP_PROPS3_THRUBITS`) where they are off the class's.

## Hooks

- `actor.h`: `AActor::ThruBits` and `AActor::SpeciesOfType`; `p_mobj.cpp`: both, the save (SAVEVER 4557, older saves
  take the class's) and `GetSpecies` on the shared class walk.
- `p_map.cpp`: `P_TeleportMove`, `PIT_CheckThing`, `P_TestMobjZ`, `CheckForActor` and the `Origin` that
  `P_LineAttack` and `P_LinePickActor` fill, and `ProcessRailHit` with the `RailData` `P_RailAttack` fills.
- `features/chase-trim/chasetrim.cpp`: `Solid`.
- `thingdef/thingdef_data.cpp`: `ALLOWTHRUFLAGS`, `ALLOWTHRUBITS`; `thingdef_properties.cpp`: `ThruBits`;
  `thingdef_expression.cpp` and `wadsrc/static/actors/actor.txt`: the readable field.
- `p_acs.h`, `p_acs.cpp`: `APROP_FUA_ThruBits`; `sv_commands.cpp`, `cl_main.cpp`, `sv_main.cpp`: its send,
  receipt and late-join update.
- `version.h`: SAVEVER 4557; `tools/data/flag-bits-snapshot.txt`: the two flags.

## Tests

- `computation/thrubits_compute_test.cpp`: the pair test, each puff rule, `ALLOWTHRUFLAGS` gating, and the
  species asked only when it matters.
- `thrubits_wire_nettest.cpp`: `SetThingProperty` carrying all 32 groups, round trips and a cut packet.
- `fuactl scenarios thrubits`: one lane a rule (spawning into, landing on, teleport-stomping, a projectile, two
  hitscans, two rails), DECORATE's field, the ACS property and a savegame; `--uzdoom` gives UZDoom's answers, and a
  build with `ActorsPass` and the puff rules off fails them.
- `fuactl scenarios netthrubits`: the server sets the pawn's groups 1 and 32, held by the server, its player's
  client and a late joiner, on the snapshot netcode (`--side lan --cvar fua_debug_netdrop=65` fails it).
- `fuactl scenarios netthrutag`: a script moves a post's groups, held by every machine and a late
  joiner, by legacy and at snapshot level 3, where the property set carries them; and two name tags.
