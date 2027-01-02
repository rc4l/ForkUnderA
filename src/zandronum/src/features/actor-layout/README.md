# AActor's field layout

An actor is 64-byte aligned (`dobject.cpp`), and `actor.h` orders AActor's fields by the passes that read them, measured with
`fua_dev_actor_access` (features/actor-access) on the Sunder MAP11 laps and on a hosted server and its client:
- line 1 holds what another actor's collision check reads;
- lines 2-3 hold the actor's own tick;
- lines 4-5 hold the render copy;
- lines 6-9 hold the links, chase and step extras;
- the cold fields follow.

Each group is 64 bytes. Adding a field to one moves every group after it, so a new field goes with the cold ones unless an
access trace says otherwise. On the three laps a monster now touches ~8 lines every tic instead of ~15.

- **Prefetch.** With the hot data packed, a tick no longer streams through the whole actor, so the hardware prefetcher stops
  pulling in the next actor's first line, and the thinker loop waited on it. `DThinker::TickThinkers` now fetches the next
  thinker's hot lines while one ticks (`TickBytes`), and the render copy fetches the lines
  `TakeActor` reads a few actors ahead (`CopyBytes`). `PrefetchAhead` does the same for a loop over a list of indices,
  as the frame's passes over the sides and sectors its walks reached are.
- **The second render word.** The render copy reads `renderflags2` every tic, so it holds line 4's place of `fillcolor`,
  which moved to the cold fields: the copy reads the stencil colour only for a style that draws with it
  (`STYLEF_ColorIsFixed`). On Sunder MAP11 (6,029 actors) a cold read of it took the actor take's median p95 from 0.307
  to 0.369 ms; in fillcolor's place it reads 0.253 against 0.252 without it, interleaved three rounds.
- **Water levels.** `UpdateWaterLevel` ran on every move and wrote `waterlevel` and `boomwaterlevel` each time, zeros on a
  dry map. It now measures into a local and stores each only when it changes (`ComputeWaterStore`), with both on line 2.
  They stay two fields: DECORATE reads `waterlevel` as a native int at its offset.
- **Collision walks.** `FBlockThingsIterator::FuaCompactFor` reads the mover's radius and missile flag once a walk, not per
  candidate.

`computation/waterlevel_compute.h`: the water stores; `actorprefetch.*`: the prefetch and the byte counts. Hooks: `actor.h` (the layout), `dthinker.cpp` (`TickThinkers`),
`features/gamecopy/gamecopy.cpp` (the actor take), `p_mobj.cpp` (`UpdateWaterLevel`), `p_local.h` and `p_maputl.cpp`
(the walk's mover values).

## Off the actor

Fields most actors never use live outside it, so every actor is smaller: 1,576 bytes became 1,080 (25 cache lines to 17).

- **Map-reset values** (`mapresetstate.h`, 136 bytes): what P_SpawnMapThing records for the map reset (special, args, tid,
  pitch, roll, scale, style, alpha, fill colour, gravity, score, health, conversation, bob phase, user variables) is
  `ZxMapResetState`, pointed to by `FuaMapReset`. `Saved()` reads a shared all-zero set for an actor that has none, as those
  fields read before; `SavedForWrite()` makes one.
- **Sent motion** (`netdelta.h`, 56 bytes): the tics and velocities a server last sent of an actor in a MoveThing are
  `ZxNetDelta`, pointed to by `FuaNetDelta` and made when the first MoveThing goes out. The snapshot carries every other
  actor's motion at the defaults, so only players and a server without snapshots make one. `lastX/Y/Z` stay on the actor:
  every spawn writes them.
- **Rare fields** (`ZxActorExt` in `actor.h`, 800 bytes): Strife's conversation, accuracy, stamina and tag; team, score
  and invasion fields; poison; ripper levels and ledger; the decal generator, start health, respawn count, fill colour,
  weapon special and fixed colormap; the dynamic lights and `fua_Material` name; DamageFactor, DamageMultiply,
  and DefThreshold, which only dealing or taking damage reads; `fua_seeBlocks`; meleethreshold, maxtargetrange,
  lastpush, lastbump, the five actor sounds and the two teleport fogs, which the access trace saw read under once in 70
  tics an actor (`report2-all.md`'s most, a missile's SeeSound) and push and bump times never. The trace counts the
  engine's reads only, not a DECORATE expression's or ACS's at the native's offset: Mass moved too and came back, as DnD
  keeps its own values in it (a drop's owner, a burn's height), each such actor then making a block of its own and its
  states reading it every tic, 3% more thinker time on the DnD lap. `FuaExt` points at the class defaults'
  block until the actor writes one of them: `Ext()` reads, `ExtW()` copies the block for this actor on the first write,
  and `SetExt()` writes only a value the actor does not already read, so spawn-time writes of the default make nothing.
  Every class's defaults own their block (`OwnExt` after `dobjtype.cpp`'s copy), so a later decal or DeHackEd write to a
  parent stays the parent's. Ownership is the owner's address, so `PClass::Extend`, whose realloc for user variables can
  move a class's defaults, hands the block back to the moved defaults (`ReclaimExt`); a child class made at the old
  address would otherwise write its parent's block. `skip_super` and DeHackEd's pickup classes copy
  another class's defaults over theirs through `CopyClassDefaults`, which keeps the block their own.
  `PClass::StaticFreeData` frees each class's block, so a class reading another's would read it
  after it is freed (TSan found DeHackEd's pickups doing so). A save writes each field where it was, so the format is
  unchanged.
- **Class-held fields** (`classfields.h`, 80 bytes): the values a class sets that nothing writes per actor (SeeState,
  the MBF21 groups, ProjectileKickback, the ripper budgets and RipSound, the push factor, UseSound,
  BounceSound, WallBounceSound, CrushPainSound, PainType and DeathType) are `ZxClassFields`, held once on the class's
  `FActorInfo::Fields` and read through `AActor::Cls()`. DECORATE properties and DeHackEd write the class's copy; a new
  class starts from its parent's (`PClass::CreateDerivedClass`, `InitializeActorInfo`), `skip_super` from AActor's, and
  DeHackEd's pickup copies from the class they copy. Fields some code rewrites on one actor stay on it: MeleeState and
  MissileState (`AScriptedMarine::SetWeapon`) and MinMissileChance (deprecated flags), and the bounce factors, which a
  `{ }` block and ACS write per actor, went to the rare-field block. Saves from 4575 leave them out; an older save's copies are read past.
  A defaults object's `Class` may be its parent's, so code holding a class reads `cls->ActorInfo->Fields`, never `Cls()`.
  The actor went from 1,096 bytes to 1,000 (18 cache lines allocated to 16), with the hot lines unchanged; timed tic by
  tic (`perf.ticprof`) over the Sunder MAP11 laps, four rounds each, thinkers took 3.1% less on Complex Doom's and 1.4%
  less on DnD's, every round.
- **Packing.** The damage fields' move took the actor to 984 bytes, still 16 lines, so the cold fields were packed: PainChance
  and four single-byte cold fields (MinMissileChance, smokecounter, FriendPlayer, hasmodel) sit in the padding after
  `movedir` and `BounceFlags`, which moves no hot field, and the rest run with no gap between them. The actor was
  960 bytes, 15 lines; the twelve fields the rare block took after it make it 896, 14 lines, with the hot lines unchanged.
  A_FastChase's strafe count later went to the rare block too, so `features/actor-refs`' `fua_index` takes its four
  bytes and the actor stays 896. PainThreshold, which scripts set per monster, came back to the actor in `fua_seeBlocks`'
  place (`features/tic-pain`).
- **Chase-trim's memo** (88 bytes): a jammed walker's blocked directions and blockers live in a pool in
  `features/chase-trim`, found by `FuaMemoIndex`; see that README.

A copied actor gets its own copy of each block (`computation/ownedblock_compute.h` for the two it owns alone). The cold
fields are ordered so no padding falls between them; Mass fills the four bytes after `id`.

- **Natives off the actor.** A DECORATE native in the rare-field block names the block it lives in: its
  `FVariableInfo` and `PSymbolVariable` carry a `MemberBlock` (`DEFINE_EXT_MEMBER_VARIABLE` gives `ExtBlock`,
  `memberblocks.*`), which finds the block for one actor, the one it reads,
  or its own when an expression asks for an address to write. An expression and `features/acs-fields` count the offset
  from there (`computation/memberblock_compute.*`), and a native on the actor has no block and counts from the actor.

Hooks: `actor.h` (the blocks and their accessors), `p_mobj.cpp` (the destructor, the copy constructor and assignment,
`Serialize`, `MarkPooled`, `PointerSubstitution`, P_SpawnMapThing's writes), `dobjtype.cpp` (each class's defaults own
their block), `dobjtype.h` (`PSymbolVariable::Block`), `thingdef/thingdef.h`, `thingdef/thingdef_parse.cpp` and
`thingdef/thingdef_expression.cpp` (the natives in the blocks), `features/acs-fields/acsfields.cpp`, `sv_commands.cpp` (the sent motion), `g_game.cpp` (the map reset's reads and copies),
`p_setup.cpp` (a map thing's user variables), `dobject.cpp` (`ResetUserVars`), `features/dynlights/a_dynlight.cpp`
(`AActor::PropagateMark` calls `MarkPooled`), and every reader and writer of a moved field through `Ext()`, `ExtW()` and
`SetExt()`. The class-held fields: `info.h` (`FActorInfo::Fields`), `dobjtype.cpp` (a class starts from its parent's),
`thingdef/thingdef_properties.cpp` (the properties and `skip_super`), `d_dehacked.cpp` (Thing patches and the pickup
copies), `p_states.cpp` (SeeState), `p_mobj.cpp` (`Serialize`, `MarkPropertySounds`), `intermission/intermission.cpp` and
`menu/playerdisplay.cpp` (a class's SeeState), `features/decorate-uzdoom/fieldreads.cpp`, and every reader through `Cls()`.

Tests:
- `tools/fuactl/scenarios/resetsaved.mjs`: a killed statue and a changed one each restored by a map reset with every saved
  value, and the changed one's special running with its map argument.
- `tools/fuactl/scenarios/rarefields.mjs`: a script's change to one statue's score, accuracy and stamina stays that
  statue's; its sibling, a child class, an heir and a later spawn read their class values through ACS properties, a
  DECORATE expression and `fua_GetField`, before and after a savegame; and 64 parents whose user variables grew their
  defaults keep their accuracy beside a child made after each (fails every run without `ReclaimExt`). The dev-mode
  `fua_dev_classblocks` counts classes reading a block they do not own; it must find none, beside a
  `skip_super` class and Freedoom's DeHackEd pickups. A run of its own reads the class-held bounce factors, push factor,
  ProjectileKickback and PainType of each statue through DECORATE and `fua_GetField`, the child's own and the
  `skip_super` class's Actor values among them, before and after the savegame; another reads Mass and the moved thresholds,
  bump time and sounds through ACS properties, DECORATE and `fua_GetField`, one statue's Mass and SeeSound set by script.
- `fuactl fixture savecompat --before BASE`: a save the build before 4575 wrote, loaded by both, traces the same.
- `computation/memberblock_compute_test.cpp`, `computation/ownedblock_compute_test.cpp`.
