# format.h: the wire format

Covers: src/zandronum/src/features/net-snapshot/format.h

## Responsibility

Everything that crosses the wire, defined once: the quantizers, the map's position frame, the
entity record and its groups, the event types, the mover records, the property and cosmetic event
codecs and the `.zsnap` file framing. The server's encoder (`capture.cpp`, `clienttrack.cpp`), the
client's decoder (`entities.cpp`), the recorders and the offline tools all use these definitions;
nothing about the layout may be restated on one side. Why the layout is what it is: the design
doc's [The entity state block](design.md#3-the-entity-state-block) and [Appendix
D](design.md#appendix-d--the-zsnap-fixture-format).

The header includes `basictypes.h`, `tables.h` and `<string.h>` and no other engine header, so the
test files and the standalone fuzzer build it without the engine ([formattest.md](formattest.md)).
Its quantizers carry 16.16 through 64-bit arithmetic, so they hold for this engine's 48.16
`fixed_t` as they did for a 32-bit one.

## Data structures

- `SnapFrame`: the map's position frame, an origin in whole units and a width in bytes per axis,
  and the clamp counter its users point at. Positions cross the wire relative to the origin; the
  server picks the frame per map and SnapJoin carries it. A map that fits +-32k has origin 0, so
  its bytes are those of the frameless format. An axis is `SNAP_FRAME_NARROW` (2 bytes) or,
  spanning past 65,535 units, `SNAP_FRAME_WIDE` (3 bytes, +-8.4 million units), and every position
  on a wide axis takes a byte more: POS, POSZ, the branch event, the local block, a polyobject's
  x/y and MOVETO target, the cosmetic events and the point sound.
  Its `genBytes` is the bytes a generation takes after a net id, `SNAP_GEN_BYTES` from v46 and
  0 before, which a reader sets from the stream's version (`FrameTakeVersion`).
- `SnapEntityState`: one entity's quantized state, its `qx`/`qy`/`qz` absolute whole units clamped
  into the frame at capture. On the server it is captured from the live actor; on the client it is
  the decoded ghost. `misc` carries the corpse, invisible, floorclip and waterlevel bits, the two
  missile bits, `MF_FRIENDLY` (bit 7, only where the legacy flag commands are suppressed), the
  4-bit checksum (bits 8-11) and the crouch value (bits 12-15), so every bit is in use. On a
  non-player, which has no crouch, bit 12 is `SNAPMISC_BURROWING`: a missile in a burrow run or,
  with neither missile bit, its actor's end (`RecordEnds`, `EndMisc`, [ended.md](ended.md)), and
  bits 13-14 (`SNAPMISC_DEATHENTRY_MASK`) the death entry its explosion took (`SnapDeathEntry`),
  Death being 0, and bit 15 (`SNAPMISC_RIDDEN`, within v42) whether something rides it, a
  sticky host's `StuckCount`, which a client's own count misses for a stick that came before
  its mirror.
- The mask byte: `SNAPGRP_POS` (x and y), `SNAPGRP_POSZ`, either of which dates the actor's place
  (`CarriesPlace`), `SNAPGRP_ANG`, `SNAPGRP_VELMISC`, `SNAPGRP_APPEAR`,
  `SNAPGRP_RENDER`, plus `SNAPGRP_EXT` (a second mask byte follows) and `SNAPGRP_EVENT` (the low
  five bits are an event type). All eight bits are used, and `SNAP_GROUP_COUNT` sizes every
  per-group report. The second byte's bits are the record mask's 8 to 15, and the third's its 16
  to 23, held in a 32-bit mask: `SNAPGRP_ENTER` (a `classId` follows) is bit 8, `SNAPGRP_HEALTH`
  bit 9, `SNAPGRP_TID` bit 10, `SNAPGRP_FLAGS` bit 11, `SNAPGRP_FLOORCLIP` bit 12, `SNAPGRP_SIZE`
  bit 13, `SNAPGRP_EXT2` bit 14 (within v41, a third mask byte follows) and `SNAPGRP_TARGET` bit
  15 (within v40), all eight (`SNAPGRP_EXTKNOWN`). The third byte holds `SNAPGRP_EXACTVEL` at bit
  16, `SNAPGRP_FADE` at bit 17, `SNAPGRP_SPAWNAGE` at bit 18, `SNAPGRP_HEAD` at bit 19 and
  `SNAPGRP_FUAINDEX` at bit 20, `SNAPGRP_SYNCKEYS` at bit 21, `SNAPGRP_FLIGHT` at bit 22 and
  `SNAPGRP_SUBTIC` at bit 23 (`SNAPGRP_EXT2KNOWN`). Each
  byte past the first is written only for a bit in it or past it, so only an enter or a
  health, TID, flags, floorclip, size, target, fade, index or synced key change, or a head, pays one. A reader
  refuses bit 15 in an older stream, which never set it (`ZSNAP_VERSION_TARGET`), bit 19
  before v45 (`ZSNAP_VERSION_HEAD`), bit 20 before v50 (`ZSNAP_VERSION_FUAINDEX`), bit 21
  before v51 (`ZSNAP_VERSION_SYNCKEYS`), bit 22 before v52 (`ZSNAP_VERSION_FLIGHT`), bit 23 before
  v54 (`ZSNAP_VERSION_SUBTIC`), and reads an older
  stream's bit 14 as `SNAPGRP_EXACTVEL` itself, with no third byte
  (`ZSNAP_VERSION_MASKEXT2`). `SNAPGRP_EXACTVEL` is not a group: like ENTER it marks
  bytes in the enter's header, and it is set only with ENTER and VELMISC.
- An enter's generations (within v46): a byte after the `classId`, its occupant's, and one
  after the shooter, the shooter's when the capture took it (`EnterHeadBytes`); TARGET's net id
  is followed by its target's, and a property set's shooter by its own under
  `SNAP_PROPS3_SHOOTERGEN`, which the writer sets whenever `SNAP_PROPS3_SHOOTER` is and the
  reader clears. The id list moves an id's generation on each time a dynamic id is freed, so a
  reference names the occupant it meant; a player's reserved id keeps its own. A TARGET change is
  a change of either, and neither is in the checksum.
- An enter's velocity remainders (within v38) follow the shooter: three little-endian signed
  16-bit words, x, y and z, each the velocity less its VELMISC step in 16.16 units
  (`QuantVelFrac`), so a step and its remainder give the exact velocity back (`VelFromWire`),
  which legacy's missile spawn sent. The server sends them on a missile's enter where that spawn
  is suppressed, level 3, and only when one is nonzero; a step clamped at 2,048 units a tic
  clamps its remainder too. A reader that meets the bit on any other record stops, since the parse
  would misalign.
- An enter's spawn age (within v42) follows the remainders: one byte, the tics from its actor's
  spawn, the tic its first tick ran on (c44d14), to the snapshot carrying it, sent under
  `SNAPGRP_SPAWNAGE` (`CarriesSpawnAge`), which
  like EXACTVEL is not a group, only from 1 to `SNAP_SPAWNAGE_HORIZON` (35) tics
  (`SpawnAgeSent`), past which no replay could use it, so an older actor's enter pays
  nothing. A new
  mirror replays its actor's life from it ([ghostactor.md](ghostactor.md)). A reader that meets
  the bit off an enter stops.
- An enter's flight (within v52) follows the spawn age: a missile its server ran through its
  shooter's lag ([missilerun.md](missilerun.md)) tells how far back its muzzle is, three signed
  16-bit words in half units, and a byte, the tics it flew from there, to where it died if it has.
  It is sent under `SNAPGRP_FLIGHT` (`CarriesFlight`), not a group, only with EXACTVEL, whose
  remainders may then all be 0, and within the spawn age's horizon. A reader that meets the bit
  without EXACTVEL stops. The byte's two highest bits, 0 in an older stream, are the tics a
  `+RANDOMIZE` start took off its first stay (`ComputeFlightPack`), which a missile that didn't fly
  tells too, with no tics, where its mirror runs its spawners.
- A record's chain head (within v45) follows an enter's bytes, or the mask on any other record:
  a dying actor's head, the state its branch entered, as a qstate word, and a byte, the tics since,
  sent under `SNAPGRP_HEAD` (`CarriesHead`), not a group, only with an APPEAR past the head, a
  missile's death, a corpse's or a state's given on the tic of the spawn (`ComputeTellsHead`), up to
  `SNAP_HEAD_HORIZON` (35) tics (`ComputeHeadAge`), so
  a record on the head or of the living pays nothing, and one past it 3 bytes (an actor's end sends
  the turns its Death took there instead, [ended.md](ended.md)), and up
  to 2 more for the mask's third byte. From v47 the byte is the tics since plus one, so a head
  left on its own tic, a zero-tic death entry the death tic's capture sees past, is told too
  (`HeadAgeTics`); v45's and v46's start at 1. A mirror sets the head on the server's tic from it
  ([ghostactor.md](ghostactor.md)). A reader that meets the bit off an APPEAR stops.
  From v53 the byte's top bit (`SNAP_HEAD_WAY`, `HeadTellsWay`) says the head is where a Death began,
  with the turns it took to its last branch in 2 bytes after it ([ended.md](ended.md)), or on an
  actor's end how far on from that state it ended (`ComputeEndSpan`). `HeadBytes`
  gives a head's bytes and `ReadHead` reads one, 0 where it is cut.
- A record's phase and carry (v54, features/subtic) follow the head's bytes: two bytes,
  the state's phase (0 to 30, or 31 for an actor tracking none yet) and its carry in 1/256 tic,
  sent under `SNAPGRP_SUBTIC` (`CarriesSubTic`), which like HEAD is not a group and is never a
  change by itself, with every APPEAR of an actor keeping sub-tic timing (a carry, speeds or
  minimums of its own, or a class with speed factors), so any other actor pays nothing. The state
  holds the phase plus one, 0 for none told (`ReadRecordSubTic`), and a reader clears both on an
  APPEAR without them. A mirror takes them on the state the record sets it to, so its frames after
  run on the server's time ([ghostactor.md](ghostactor.md)). A reader that meets the bit off an
  APPEAR stops.
- HEALTH, after RENDER, is the actor's health less its class base (`HealthBase`, the class's
  spawn health at the skill), clamped into 31 bits by `QuantHealth`. **A reader tells 2 bytes
  from 4 by the low bit of HEALTH's first byte** (`SNAP_HEALTH_WIDE_FLAG`): clear, it is a
  little-endian 16-bit word whose top 15 bits are the signed value (-16384 to 16383); set, a
  32-bit word whose top 31 bits are. The writer takes the narrow form whenever the value fits
  (`VarIsNarrow`). It is captured only where the legacy `SERVERCOMMANDS_SetThingHealth` is
  suppressed (`SuppressesLegacy` at `SNAPLEGACY_EXISTENCE`) and never for a player, 0 everywhere
  else, and an enter carries it only off the base (`EnterMask`), so an unhurt actor costs
  nothing. A record carrying HEALTH is never held out of a client's view or past the cull, as a
  missile is not ([clienttrack.md](clienttrack.md)), so a wound lands within a tic, as below
  level 3 the legacy `SendWoundedHealth` sends a wounded non-player's health at the end of the tic
  it was hurt in.
- TID, after HEALTH (from v37), is the actor's TID in HEALTH's form, read by the same helpers
  (`VarBytes`, `PutVar`, `ReadVar`, `VarBytesAt`; `SNAP_TID_WIDE_FLAG` equals HEALTH's) and clamped
  into 31 bits by `QuantTid`. It is captured only where the legacy `SERVERCOMMANDS_SetThingTID` is
  suppressed, the same `SuppressesLegacy` test, so never for a player and 0 below level 3, where
  the hidden legacy copy holds it. An enter carries it only when nonzero, so an untagged actor
  costs nothing, and no dirty mark is needed: the capture's diff sees every change, the paths
  legacy never sends included. A record carrying TID is never held out of view or past the cull,
  so a client script finds a retagged actor at once.
- FLAGS, after TID (from v38), is the actor's 14 flag words (legacy's flagsets less `STFlags`, in
  `flags_compute.h`'s order) each as its difference from the class's: a 16-bit word mask, then 4
  bytes for each word it sets, so a reader sizes it from its first two bytes (`FlagGroupBytes`) and
  skips a word past the 14 it knows. Only the carried bits ride: the capture masks out the bits the
  module sets on a mirror itself but `MF5_NOINTERACTION`, `MF_FRIENDLY`, which `misc` carries, and
  the engine-internal list (`ComputeFlagCarried`), at an enter as on every change. It is captured
  only where the legacy `SERVERCOMMANDS_SetThingFlags` is suppressed, the same `SuppressesLegacy`
  test, and an enter carries it only off the class's. The state holds the words' mask and digest
  (`SummarizeFlagWords`), which `DiffMask` compares and `StateChecksum` sums when a word is set; the
  words themselves are held per id beside it, on the server by the capture and on the client by the
  decode, and `WriteGroups` and `ReadGroups` take them apart.
- SIZE, after FLAGS (within v38), is the actor's radius and height, each as its difference from
  the class's in sixteenths of a unit: two little-endian signed 16-bit words, radius first, rounded
  to nearest and clamped to +-2,048 units (`QuantSize`); `SizeFromWire` adds the difference back to
  the class's, never below 0. Unlike HEALTH, TID and FLAGS it is captured at every level, since a
  mirror never reads its hidden legacy copy's size, and it is never captured for a player, whose
  live height is its crouch. An enter carries it only off the class's. A death's height (a quarter
  of the live one, or the class's death height) and a crush's zero are such changes, one record
  each, as is a corpse's raise back to the class's.
- FLOORCLIP, after SIZE (within v38) though its bit is below SIZE's, is the actor's floorclip
  in sixteenths of a unit: one little-endian signed 16-bit word, rounded and clamped as SIZE's
  difference is (`QuantFloorClip`), and `FloorClipFromWire` gives it back, negative included. It is
  captured for every actor, players too, at every level, since no mirror runs `P_HitWater`, whose
  small splash sinks 12 units, or the actions that sink and raise an actor; an enter carries it only
  when nonzero. Entering or leaving a liquid's terrain is one record.
- TARGET, after FLOORCLIP (within v40), is a monster's target (`MF_COUNTKILL` or `MF3_ISMONSTER`,
  neither a missile nor a player) as its NetID in one little-endian 16-bit word, 0 for none and for
  every other actor. It is captured at every level and kept through the monster's death, so a
  corpse sends no record for it, and an enter carries it only when nonzero. A level-3 mirror's
  scripts and missile actions read it ([ghostactor.md](ghostactor.md)).
- FADE, after TARGET (within v41), is a pulse's or stealth fade's anchor (`fade_compute.h`) in 9
  bytes: the kind in the low nibble of a byte and the direction plus one in its high, then the
  anchor's server game tic and its exact 16.16 alpha, four little-endian bytes each. A kind past
  the stealth fade's, a direction past 1 or an alpha outside 0 to opaque reads as none
  (`ReadFadeGroup`). It goes on change and is resent until acked like any group, an enter carries
  it only when held, and a mirror steps the alpha from it ([ghostactor.md](ghostactor.md)).
- FUAINDEX, after FADE (within v50), is the actor's script index (`AActor::fua_index`,
  [Actor handles](../modding/acs/Actor_handles.html)) in HEALTH's two forms, 2 bytes up to 16383
  and 4 above, below `SNAP_FUAINDEX_LIMIT` (2^20). The state keeps it in its tail padding
  (`FuaIndexOf`, `SetFuaIndex`, which reads a value out of range as none), so it adds no byte to
  `SnapEntityState`. It is captured at every level, goes on change, an enter carries it only when
  set, the checksum folds it only when set, and its record ranks with the enters (`ComputeTier`).
- SYNCKEYS, last (within v51), is an actor's synced data keys (`features/actor-sync`,
  [FUASYNC](../modding/lumps/FUASYNC.html)): a byte of which are set and one of which of those aren't
  zero, each key by its place in its class's declarations, then 4 bytes for each that isn't zero, 34 at
  most. A value bit without its set bit gives nothing. The state holds the two masks and a generation,
  in what was padding (`SnapEntityState` stays 88 bytes), and the values lie apart (`SnapSyncValues`),
  as FLAGS' words do. `DiffMask` compares the generation alone, the checksum sums the masks alone and
  only with a key set, and an enter carries the group only with a key set, so a class that declares
  none sends no byte.
- APPEAR, the one variable group, takes no mask bit: the top bit of its first byte picks the form.
  Narrow, 2 bytes: `[0ttttttt]` (qtics 0-127), then the state offset at depth 0. Wide, 4 bytes:
  `[1aaaaaaa]`, qtics, then the 16-bit `qstate`. Nearly every record is narrow; qtics is what forces
  the wide form, often enough in some scenes that it is a real path. Within v42 the wide form's
  low 7 bits are the record's age (`SNAP_APPEAR_AGE_MASK`): the tics since the server entered
  the state, 0 for a record sent on the tic it changed, at most 127 and at most 254 less
  qtics (`TicAge`, `AppearAgeSent`; at a cap `ComputeAppearAgeHeld` says so), so a late record goes wide
  and an on-time one is written as before; v41's wide first byte was the flag alone, so an
  older stream reads 0. The server sends qtics as it is at the snapshot, and the reader adds
  the age back (`StampAppearTics`), so qtics is the state's tics at its entry either way.
- RENDER: translation index (16 bits) | legacy style index (5) | alpha in 1/63rds (6) | translation
  type (5), the word fully packed.
- Event types: `SNAPEV_BRANCH`, `SNAPEV_PSPRITE`, `SNAPEV_LOCAL`, `SNAPEV_BRANCHAGED`,
  `SNAPEV_BRANCHHEAD` (fixed length; from v43 a branch observed after its state's entry, its age a
  byte after the tic, and from v45 one past a dying actor's chain head, as v43's with the head's
  qstate and age last, the age a record's head's, 3 bytes more, 4 over an on-time branch),
  `SNAPEV_PSPRITEHELD` (fixed length, v49: a psprite record with an attack button down, a byte after
  the layers holding the `SNAP_PSPR_ATTACK` and `SNAP_PSPR_ALTATTACK` bits and, above them, the
  weapon's entries modulo `SNAP_PSPR_ENTRIES`, 64), `SNAPEV_PSPRITEJUMPED` (fixed length, v49: that
  byte whatever is held, then the number of the last jump told), `SNAPEV_BRANCHDIED` (fixed length,
  v52: a branch of an actor whose death or flight's end the server saw, in `SNAPEV_BRANCHHEAD`'s
  bytes, its head age 0 for no head), `SNAPEV_BRANCHWAY` (fixed length, v53: a death's branch whose
  head tells its way, `SNAPEV_BRANCHDIED`'s bytes and the turns last), and the self-describing
  `SNAPEV_MOVER`, `SNAPEV_PROPS`, `SNAPEV_DETOUR`, `SNAPEV_TELEPORT` and, from v48, `SNAPEV_FREEZE`
  (types 16-31 carry their own length: a byte of 1-254 (`SNAP_EVLEN_MAX`), or from v39
  `SNAP_EVLEN_WIDE` and two little-endian bytes). Payloads are `SnapPSpriteState`, `SnapLocalState`,
  the mover structs and `SnapProps`, a detour's its tic and the state it entered, and a teleport's
  its game tic alone. A freeze is the level's, under id 0 as a mover: the newest server tic it tells
  and 32 bits, bit k for whether a time freezer held the actors on the tic k before that one.
- `SnapProps`: an entity's material and drawing properties, by flag -- `SNAP_PROPS_SCALE` (scaleX
  and scaleY at 1/256 in two bytes each), `SNAP_PROPS_ROLL` (the top 16 bits of the angle, as its
  own command sends), `SNAP_PROPS_MATERIAL` (a name with its length first, `SNAP_PROPS_MATNAME_MAX`
  at most; a length of 0 means "no material"), `SNAP_PROPS_UNIFORMS` (a set mask, then four floats
  per set slot, `SNAP_PROPS_UNIFORM_SLOTS` of them), `SNAP_PROPS_ARGS` (a set mask, then each set
  arg as four signed bytes, `SNAP_PROPS_ARG_COUNT` of them; a mask bit past them is a bad body),
  `SNAP_PROPS_STENCIL` (three RGB bytes), `SNAP_PROPS_GRAVITY` (a signed 8.8) and `SNAP_PROPS_MORE`,
  a second flags byte after every first-byte field, whose `SNAP_PROPS2_ALPHA` carries an exact alpha
  in 16 bits, `SNAP_PROPS2_SPRITE` a copied sprite, its frame and the qstate it is drawn in (5
  bytes), or a kept look with `SNAP_STATE_KEPT` or `SNAP_STATE_KEPT_BARE` for the qstate, `SNAP_PROPS2_OFFSET` the sprite offset as two floats, `SNAP_PROPS2_VIEW` and
  `SNAP_PROPS2_SPRITEANGLES` the three view angles and the two sprite angles in signed 1/64ths of a
  degree, and `SNAP_PROPS2_TEAM` and `SNAP_PROPS2_FRIEND` a non-player's `DesignatedTeam` and
  `FriendPlayer`, a byte each. The second byte's `SNAP_PROPS2_MORE` announces a third after its
  fields, whose `SNAP_PROPS3_SPECIES` carries a species off the class's as a name with its length
  first (`SNAP_PROPS_SPECIES_MAX` at most), `SNAP_PROPS3_SHOOTER` a missile's shooter off the
  one its enter named, as a 2-byte NetID, and `SNAP_PROPS3_LIGHTS` the attached lights: a count
  (`SNAP_PROPS_LIGHTS_MAX` at most), then each light's id and GLDEFS definition as names with
  their lengths first (`SNAP_PROPS_LIGHTNAME_MAX` at most), a definition length of 0 being a
  direct light's, whose type, colour, two radii and flags follow (`SNAP_PROPS_LIGHTLOOK` bytes),
  `SNAP_PROPS3_THRUBITS` the ThruBits groups off the class's in four bytes, and `SNAP_PROPS3_TAG`
  a name tag off the class's as its unresolved text with its length first (`SNAP_PROPS_TAG_MAX` at
  most), a length of 0 meaning none where the class has one, and `SNAP_PROPS3_VISIBLE` the visible
  rotation off the class's, its start and end angle and pitch in signed 1/64ths of a degree. The
  third byte's `SNAP_PROPS3_MORE` announces a fourth after its fields (0x40 is free), whose
  `SNAP_PROPS4_MEMBERS` carries the members a block or script set, told where legacy's command
  would have gone and held until the next: a mask (`SNAP_PROPSM_`), then each set member in mask
  order as four signed bytes, a `fixed_t`'s raw or the int itself -- speed, friction, the step and
  drop-off heights, special, reaction time, and the two bounce factors, an actor's own since #669.
  `SNAP_PROPS4_MARINE`
  carries a scripted marine's sprite override in two bytes, which `AScriptedMarine::Tick` draws
  over its spawn sprite. `SNAP_PROPS4_USERWORDS`, after it, carries, where a spawner or synced
  `A_Jump` parameter reads one of the class's user variables, each word of them off the class's:
  a two-byte count (`SNAP_PROPS_USERWORDS_MAX` at most, sized so the widest set fits the 8192
  bytes a client takes in one payload), then each word's index from its nearest native class's
  size in two bytes and its four bytes, a double being two words, as `SnapUserWords` packs them.
  The set itself keeps only their count and `UserWordsHash` over them, so a value moving moves
  the set; the writer is given the words, and `ReadProps` points at them in place
  (`ReadPropsWords`). After the words, features/subtic's timing values travel the same way
  (`SnapTimingBytes`): `SNAP_PROPS4_SPEEDS` the actor's own speed factors and
  `SNAP_PROPS4_MINTICS` its own minimums, each a block of a four-byte phase mask (bits 0 to 30),
  whose bit 31 (`SNAP_PROPS_PHASES_FRAME`) says a second four-byte mask follows naming the set
  phases a frame set rather than a script (refused when none or not among the set ones), then
  four bytes for each set phase, 16.16 (`WritePhaseValues`, `ReadPhaseValues`,
  `PhaseValuesBytes`); then `SNAP_PROPS4_WEAPONS`, a pawn's held weapons with values of their own,
  a count byte whose `SNAP_PROPS_WEAPONS_MORE` says the pawn holds more than were told, the ready
  and pending weapons first, then for
  each its class's network index in two bytes, a byte naming its blocks and those blocks
  (`WriteTiming`, `ReadTiming`). At most `SNAP_PROPS_WEAPONS_MAX` (8) are told, and only as many
  as `TimingWeaponRoom` leaves past the words and the actor's own blocks, so the widest set still
  fits one payload. A list without MORE is the pawn's whole: a weapon it leaves out has no values.
  The set keeps each block's `PropsBytesHash` (`TimingHashes`), so a value moving moves the set's
  bit for that block, and the writer drops a timing flag no bytes back. Last, `SNAP_PROPS4_HIDDENFROM` names in two
  bytes the actor whose own view leaves this one out, a `MASTERNOSEE` actor's master, which no client
  is told otherwise. An older writer's `SNAP_PROPS4_USERVARS`, a one-byte count of 8 at most
  before the marine's sprite, still reads, as this build's flag. A reader older than a third- or
  fourth-byte flag skips its field with the bytes after it, so none takes a version. The writer sets
  each MORE from the byte after it alone and the reader strips it; `SNAP_PROPS2_KNOWN`,
  `SNAP_PROPS3_KNOWN` and `SNAP_PROPS4_KNOWN` are what this build writes. A body past 254 bytes
  takes the wide length. `SNAP_EVBYTES_PROPS` is the longest event payload there is, so it, not the
  mover's, is what `SNAP_EVBYTES_MAX` follows; a set's user-variable words come past it, and its
  writer sizes for them.
- `SnapIdCursor`: the previous record's id while one payload is written or read.
- Mover bodies: `SnapMoverPlat`, `SnapMoverCeiling`, `SnapMoverFloor` (two shapes, `SNAPMVF_STAIR`),
  `SnapMoverDoor`, `SnapMoverElevator`, `SnapMoverPillar`, and `SnapMoverPoly` with its
  `SnapPolyEntry` actions. The envelope is class, flags, index, generation (`SNAPMV_HEADER_BYTES`).
  A body carries what its thinker's `Serialize` carries, plus the plane or planes. A ceiling and a
  floor leave out `m_Texture` (a local index into client-extensible content; the texture crosses by
  name on SetSectorFlat) and `m_NewSpecial`, both read only at a terminal pastdest. A floor's stair
  shape adds the six stair fields, `m_OrgDist` among them, since the client runs the stair
  countdown itself. An elevator's or a pillar's GONE carries both planes, since either can end with
  one short of its target. `SNAPMV_ANIMDOOR` is declared and never written: an animated door is
  replicated by its effects.
- Cosmetic events: `SnapCosGeneric`, `SnapCosBlood`, and `SnapCosCursor`, which reads past its end
  the way `BYTESTREAM_s` does. `SVC2_SNAPCOSMETIC` is the map stamp (a byte), a count (a word), then
  each event's flags byte and body. Generic: class, x y z, an angle byte, velocity, then the state
  and extras by flag, the last of them `SNAP_COSX_TID`, the four-byte TID an ACS spawn gave a
  client-side actor, which its client copy takes before its first state runs. Blood: x y z, a direction byte, a damage byte, the originator. Splatter: x y
  z, the originator.
- Sizes that bound buffers, in the widest frame: `SNAP_MAX_RECORD_BYTES` (115 narrow, as
  `SNAP_MAX_RECORD_BYTES_NARROW`; `RecordBytesMax` for a frame), `SNAP_MAX_EVENT_BYTES`,
  `SNAP_MAX_EMIT_BYTES`, `SNAPMV_BODY_MAX`, `ZSNAP_MAX_RAWSIZE`. A compile-time assertion holds
  `SNAP_EVBYTES_MAX` above every type's payload, so a new one cannot undersize an event buffer.
- Versions: `ZSNAP_VERSION` and `ZSNAP_VERSION_MIN` (22, where APPEAR took two widths). What each
  version since v22 changed, and how this reader handles it:
  - v23: event types 16-31 reserved as self-describing.
  - v24: `SNAPEV_MOVER`.
  - v25-27: mover classes CEILING, FLOOR (two body shapes) and DOOR.
  - v28: the envelope's generation byte, read as 0 from an older envelope
    (`MoverHeaderBytes`); a v27 door's `botSpot` is read in the new encoding and
    range-checked.
  - v29-31: ELEVATOR with GONE's NOFLOOR and NOCEILING, PILLAR, and POLY, the first variable-length
    body (`SNAPMV_BODY_MAX` 128; `SNAPMVF_POLY` retired).
  - v32: `SNAP_CLASS_TARGET` on a missile enter; older streams never set it.
  - v33: the map's position frame in the `.zsnap` header (`ZSNAP_HEADER_FRAME` bytes after
    `ZSNAP_HEADER_SIZE`); the payload is v32's, and an older file is read in the narrow frame at
    origin 0.
  - v34: a frame axis may be wide (`SNAP_FRAME_WIDE`), widening every position on it; a narrow
    frame's payload is v33's.
  - v35: a mover envelope's sector index is four bytes on a map of more than 65,535 sectors
    (`SNAPMV_INDEX_WIDE`), and the width that says which rides in the `.zsnap` header
    (`ZSNAP_HEADER_FRAME35`), in `SnapJoin` and in the `.csnap` map record; a map within the
    narrow width is v34's, byte for byte.
  - v36: bit 5 is `SNAPGRP_EXT`, announcing a second mask byte, `SNAPGRP_ENTER` is that byte's
    bit 0 and `SNAPGRP_HEALTH` its bit 1, and a record carrying neither is v35's, byte for byte.
    A v35 or older stream's bit 5 is read as `ENTER` with no second byte
    (`ZSNAP_VERSION_MASKEXT`), and carries no health.
  - v37: `SNAPGRP_TID` is the second byte's bit 2, after HEALTH. A record without it is v36's,
    byte for byte, and a v36 stream never sets the bit, so the oldest readable version stays.
  - v38: `SNAPGRP_FLAGS` is the second byte's bit 3, after TID, `SNAPGRP_SIZE` its bit 5, after
    FLAGS, `SNAPGRP_FLOORCLIP` its bit 4, after SIZE, and `SNAPGRP_EXACTVEL` its bit 6, an enter's
    velocity remainders after the shooter. A record without any of them is v37's, byte for byte,
    as above.
  - v39: a self-describing length byte of 255 (`SNAP_EVLEN_WIDE`) says two little-endian bytes of
    length follow, so a property set may pass 254 bytes; no older stream wrote 255, so the oldest
    readable version stays. Within it the props' second flags byte gains `SNAP_PROPS2_MORE` and a
    third byte, and a non-player's misc bits 13-14 the death entry, 0 being Death as before.
  - v40: the second mask byte's bit 7 is `SNAPGRP_TARGET`, a monster's target after FLOORCLIP.
    An older reader refuses the bit, so the version moves; the oldest readable version stays.
    Within it the props' third byte's 0x80 opens a fourth, whose `SNAP_PROPS4_MEMBERS` carries
    the members a block or script set, `SNAP_PROPS4_USERVARS` a spawner's user variables and
    `SNAP_PROPS4_MARINE` a scripted marine's sprite; a reader without them skips them by the
    length.
  - v41: the second mask byte's bit 6 is `SNAPGRP_EXT2`, announcing a third byte, whose bit 0 is
    `SNAPGRP_EXACTVEL`, moved from bit 6, and bit 1 `SNAPGRP_FADE`, a fade's anchor after TARGET.
    An older stream's bit 6 is read as EXACTVEL with no third byte (`ZSNAP_VERSION_MASKEXT2`).
  - v42: the third mask byte's bit 2 is `SNAPGRP_SPAWNAGE`, an enter's spawn age after its
    remainders, the wide APPEAR's low 7 bits a late record's age, and a non-player's misc bit
    15 `SNAPMISC_RIDDEN`. An older reader refuses the bit, so the version moves; an older
    stream's wide APPEAR reads as on time, so the oldest readable version stays.
  - v43: event type 3 is `SNAPEV_BRANCHAGED`, a branch event with its state's age after its tic,
    which a reader dates the state by and the position not. An older reader stops at the type,
    so the version moves; an older stream has none, so the oldest readable version stays.
  - v44: the enter's spawn age counts from the tic its actor's spawn ran on, where it first
    ticked, a tic more than v43's, which an older reader replays a tic late, so the version
    moves; the layout is v43's, so the oldest readable version stays.
  - v45: the third mask byte's bit 3 is `SNAPGRP_HEAD`, a dying actor's chain head after
    an enter's bytes, and event type 4 `SNAPEV_BRANCHHEAD`, a branch event with the head after
    its position. An older reader refuses both, so the version moves; an older stream has
    neither, so the oldest readable version stays.
  - v46: an enter's `classId` and shooter, and TARGET's net id, each take a generation byte
    after them (`ZSNAP_VERSION_GEN`). An older reader would misalign, so the version moves; an
    older stream is read with `genBytes` 0, so the oldest readable version stays.
  - v47: a chain head's age byte is its tics since plus one (`ZSNAP_VERSION_HEADTIC`), so a head
    left on its own tic, which v46 could not tell from none, is sent. An older reader would date
    every head a tic early, so the version moves; an older stream's byte is read as the tics
    since, so the oldest readable version stays.
  - v48: the self-describing `SNAPEV_FREEZE`. An older reader skips it by its length, but the
    server now withholds the position and state a mirror derives over the tics that ran alone, which
    such a reader would carry through a freeze, so the version moves; an older stream has none and
    reads as never frozen, so the oldest readable version stays.
  - v49: event type 5 is `SNAPEV_PSPRITEHELD`, a psprite record with an attack button down, and
    type 6 `SNAPEV_PSPRITEJUMPED`, one of a player whose weapon has jumped. An older reader stops at
    either type, so the version moves; an older stream has none and its players read as holding
    neither button and never jumping, so the oldest readable version stays.
  - v50: the third mask byte's bit 4 is `SNAPGRP_FUAINDEX`, an actor index after FADE
    (`ZSNAP_VERSION_FUAINDEX`). An older reader refuses the bit, so the version moves; an older
    stream has none, so the oldest readable version stays.
  - v51: the third mask byte's bit 5 is `SNAPGRP_SYNCKEYS`, an actor's synced keys after FUAINDEX
    (`ZSNAP_VERSION_SYNCKEYS`). An older reader refuses the bit, so the version moves; an older
    stream has none, so the oldest readable version stays.
  - v52: the third mask byte's bit 6 is `SNAPGRP_FLIGHT`, a missile's flight from its muzzle after
    its enter's spawn age (`ZSNAP_VERSION_FLIGHT`), and event type 7 is `SNAPEV_BRANCHDIED`, a
    death's branch. An older reader refuses both, so the version moves; an older stream has
    neither, so the oldest readable version stays.
  - v53: a chain head's age byte takes a top bit, `SNAP_HEAD_WAY`, with a Death's turns after it
    (`ZSNAP_VERSION_WAY`), and event type 8 is `SNAPEV_BRANCHWAY`. An older reader would misalign, so
    the version moves; an older stream has neither, so the oldest readable version stays.
  - v54: the third mask byte's bit 7 is `SNAPGRP_SUBTIC`, a record's phase and carry after the
    head (`ZSNAP_VERSION_SUBTIC`), and a property set's fourth byte carries the timing values. An
    older reader refuses the bit, so the version moves; an older stream has none, and its records
    read as telling none, so the oldest readable version stays.
  - v55: a flight's two highest bits are the tics its first stay was cut by, an actor's end may tell
    under `SNAP_HEAD_WAY` how far on it ended, and a property set's fourth byte names the actor whose
    view leaves this one out (`SNAP_PROPS4_HIDDENFROM`). An older reader would take a cut for a longer
    flight and the tics for turns, so the version moves; an older stream has those bits clear, so the
    oldest readable version stays.

  `SNAPEV_PROPS` arrived after v34 and moved no version: a self-describing type is skipped by a
  reader that does not know it, which is what the version rule below means by not a break.
  `SNAP_PROPS_ARGS` is appended after the uniforms within v37 for the same reason: a reader
  without it stops at the uniforms and the length byte skips the rest. The stencil, the gravity and
  the second flags byte are appended after the args within v38 by the same rule, and the second
  byte's fields after the alpha, the team and friend player last. The third byte came with v39,
  as its widest set needs the wide length, which an older reader takes as a bad one.

## Public functions

Quantizers and packing:
- `QuantHealth`: health less its class base, as HEALTH carries it.
- `QuantPos`, `QuantPosIn`, `QuantAngle`, `QuantPitch`, `QuantVel`, `QuantAlpha`, `QuantGravity`,
  `QuantDegrees`, `QuantViewAngle` and `Dequant*` (9): position (one unit, rounded, into a given
  frame or the narrow one at origin 0), angle (12 bits), pitch (10 bits), velocity (1/4 unit,
  clamped, rounded), alpha (1/63rds, so opaque round-trips), a gravity factor (a signed 8.8,
  truncated and clamped), degrees (signed 1/64ths, clamped at 512 either way) and a view angle's
  BAM through those degrees, so a whole degree comes back exact where the BAM's top 16 bits would
  not keep 30 or -15.
- `ExactAlphaOf`, `HeldAlpha`: an alpha off the 63rds in 16 bits, 0 for one the 63rds hold (0,
  opaque, past it, or on a 63rd); and the alpha a 63rd draws at, the exact one while it rounds
  there.
- `QuantVelFrac`, `VelFromWire`: a velocity's remainder below its step, and the exact velocity
  from both.
- `PosToUnits`: a quantized position in map units, for the server's distance tests.
- `WirePitch`: the 8 pitch bits that cross; every held or compared pitch goes through it.
- `PackSpriteFrame`, `SpriteFromPack`, `FrameFromPack`: sprite and frame in 16 bits.
- `PackRenderState`, `TranslationFromState`, `StyleIndexFromState`, `AlphaFromState`: translation,
  legacy style index and alpha in 32 bits.
- `PackEffects`, `UnpackEffects`: `AActor::effects` in one byte.
- `QuantCrouch`, `CrouchFromWire`: the crouch factor as 16 steps; `FRACUNIT` is passed in.

The map's position frame:
- `FrameNarrow`, `FrameFromExtent`: the frame of a map that fits +-32k, and the frame for a map's
  extent within the engine's range: origin 0 while the extent and its margin
  (`SNAP_FRAME_MARGIN_XY`, `SNAP_FRAME_MARGIN_Z`) fit, else centred on it, wide on an axis spanning
  past 65,535 units, and flagged as overflowing past 16,777,215.
- `FrameWidest`: every axis wide, for a budget that must hold in any frame (the polyobject
  capture's, and the buffer constants'). `FrameWidthKnown`: whether a width read from a file
  or a command has an encoding. `FrameExtra`: the bytes an axis adds over narrow.
- `FrameLo`, `FrameHi`, `FrameClamp`: an axis's whole-unit bounds, and a value clamped into them,
  never wrapped, and counted through `pClamped`.
- `FloorPosIn`: a position floored into the frame, for the fields that have always floored.
- `PosBytes`, `PosRel`, `PosAbs`, `PutPosIn`, `ReadPosIn`: a whole-unit position relative to the
  origin in its axis's width, as a value or on the wire.
- `FixedBytes`, `OriginFixed`, `PutFixedIn`, `ReadFixedIn`: a 16.16 position relative to the origin,
  the axis's width plus two bytes of fraction, clamped and counted.
- `PutSigned`, `ReadSigned`: a signed little-endian value of two to five bytes. `ReadFixed32`
  reads a whole 16.16 word as this engine's `fixed_t`.
- `ZsnapHeaderBytes`: the `.zsnap` header's size for a file's version.

Entity records:
- `DiffMask`: the one definition of what changed between two states. `LaunchOwes` adds a missile's
  place to its new velocity, or a client would fly one that had stood on from the tic it was last
  told its place, all at once. `EndOwes` is that for an actor's
  last record, which tells its state and the way from it even to a client that had it in that state.
- `EnterMask`: an enter's mask, every group with HEALTH only off the class base, TID, SYNCKEYS
  only when set and FLAGS only off the class's.
- `StartEnter`: the zero, but for its id and class, that every side lands an enter's groups on.
- `StateChecksum`: the 4-bit checksum of a state's full post-decode value.
- `GroupBytesBeforeAppear`: bytes before APPEAR, a function of the mask and the frame. The group
  length functions all take the frame, since POS and POSZ widen on a wide axis.
- `GroupBytes`: the widest a mask can be; the only one that may size a buffer.
- `GroupBytesFor`: what the writer will emit for this state; what a census adds up.
- `GroupBytesRead`: what a reader must consume, read from the record's bytes.
- `AppearIsNarrow`, `AppearBytes`: the 2- or 4-byte APPEAR form.
- `VarIsNarrow`, `VarBytes`, `VarBytesAt`, `PutVar`, `ReadVar`: the 2- or 4-byte form HEALTH and
  TID share.
- `QuantTid`: a TID as TID carries it.
- `QuantSize`, `SizeFromWire`: a radius or height as SIZE carries it, and back from the class's.
- `QuantFloorClip`, `FloorClipFromWire`: a floorclip as FLOORCLIP carries it, and back.
- `FlagGroupBytes`, `SummarizeFlagWords`: FLAGS' size from its word mask, and a state's mask and
  digest of its flag words.
- `SyncKeyBytes`, `ReadSyncKeysGroup`, `CopySyncKeys`: SYNCKEYS' size from its second mask, its read, and
  what a state holds of it.
- `RecordBodyBytes`: what `WriteRecordBody` writes for a record, which the emitter's budget takes.
- `WriteGroups`, `ReadGroups`, `MergeGroups`: write, read and overlay groups through the codec.
  `WriteGroups` takes the state the receiver will hold, for the checksum, and both take the flag
  words and the synced values apart from the state; `MergeGroups` copies FLAGS' mask and digest and
  SYNCKEYS' masks and generation.
- `RecordMaskBytes`, `WriteRecordMask`, `ReadRecordMask`: the mask's one to three bytes.
  `ReadRecordMask` takes the first byte, the event bit already tested, and the stream's version,
  and returns the bytes it took past it, or `SNAPMASK_TRUNCATED`, or `SNAPMASK_UNKNOWN` for a
  second- or third-byte bit this reader does not know, whose length it cannot know either.
- `GroupBit`: each group's bit in the order every per-group tally and its names keep, SYNCKEYS last.
- `WriteRecordBody`, `WriteRecord`: a body (mask, `classId` on an enter, shooter NetID behind
  `SNAP_CLASS_TARGET`, velocity remainders, groups), or a whole record with its id for one-pass
  producers. The writer sets or clears `SNAPGRP_EXACTVEL` itself, by `CarriesVelFrac`, and
  `RecordBodyBytes` counts by the same rule; `ReadVelFrac` reads the remainders, `ReadFlight` a
  flight, which `CarriesFlight` rules, and
  `EnterHeadBytes` sizes an enter's class and shooter with their generations.
- `IdGapBytes`, `PutIdGap`, `ReadIdGap`, `IdCursorReset`, `RecordIdBytes`, `WriteRecordId`,
  `ReadRecordId`: the id encoding (raw first id, then varint gaps mod 2^16).
- `Read16`, `Read32`, `Put16`, `Put32`: little-endian primitives.

Missiles and extrapolation:
- `MissileFlagged` and the predicates `Is*` (4): ballistic, gravity-ballistic, suppressible and
  steering. The two misc bits are a three-way class; read them through these.
- `ExtrapBallistic`, `ExtrapLaw`: where a ghost flying unaided is after n tics, straight or under
  the gravity law. One implementation for the client's sampler and the server's suppression.
- `AppearExempt`: the appearance-suppression control group (one id in
  `SNAP_APPEAR_EXEMPT_STRIDE`).

Events:
- `EventSelfDesc*` (2): whether a type carries its own length, and whether this build knows it.
- `EventBytes`, `EventRecordBytes`: a fixed type's payload, and how far any event reaches
  (`SNAPEVLEN_OK`: skip it, or read `n` bytes; `SNAPEVLEN_UNKNOWN`: a fixed-length type this build
  does not know, which stops the parse; `SNAPEVLEN_BAD`: truncated, or a self-describing length of
  0). It is the one skip contract, and every walk over a payload goes through it.
- `EventLengthLead`, `EventLengthOf`: the bytes a self-describing length takes, one or a wide
  one's three, 0 where the buffer cuts it, and the body length they give.
- `WriteEventBody`, `ReadEvent`: a branch event, with the game tic it was observed on, aged
  where its state's `appearAge` is past 0. `EventIsBranch`: any of the branch types. A death's
  (`SNAPEV_BRANCHDIED`) stays one whatever its age and head, 4 bytes over an on-time branch, and one
  whose head tells a way is `SNAPEV_BRANCHWAY`, 2 more. `EventIsDeath`: either of the two.
  `WriteEventBody` also writes a detour (`SNAPEV_DETOUR`, `SNAP_EVBYTES_DETOUR`): its length byte,
  the tic, and the zero-tic state its `SetState` entered; `ReadDetour` reads the body behind the
  length, false when short. Self-describing, so it moved no version.
  `WriteEventBody` also writes a teleport (`SNAPEV_TELEPORT`, `SNAP_EVBYTES_TELEPORT`): its length
  byte and the tic, and `ReadTeleport` reads the body behind the length, false when short.
  Self-describing, so it moved no version.
- `WriteFreezeBody`, `ReadFreeze`: the level's freeze (`SNAPEV_FREEZE`, `SNAP_EVBYTES_FREEZE`), its
  length byte, tic and bits, the read false when short (v48).
- `WritePSpriteBody`, `ReadPSprite`, `WriteLocalBody`, `ReadLocal`: the psprite and local-block
  payloads. A psprite record's type is `SNAPEV_PSPRITEJUMPED` once a jump of the player's was told,
  else `SNAPEV_PSPRITEHELD` where a button is down and `SNAPEV_PSPRITE` where neither is, which
  `EventIsPSprite` answers for all three and which tells the reader what follows: the buttons and
  the entry count (`counted`), and the jump's number. `PSpriteMoved` is whether two records differ
  in what sends one: the weapon, a layer's state, a button, the count of the weapon's state entries
  or the jump's number, and never a state's tics.
- `CarriesSubTic`, `ReadRecordSubTic`: whether a record carries its phase and carry, the one
  rule its writer and every reader keep, and the two bytes into the state.
- `PropsBytesHash`, `PhaseValuesBytes`, `WritePhaseValues`, `ReadPhaseValues`, `WriteTiming`,
  `ReadTiming`, `TimingHashes`, `TimingWeaponRoom`: a set's timing values, a block's hash, size,
  write and read, all of them written and read with where each block ends, their hashes from
  that, and the room the held weapons may take. `computation/subticwire_compute.cpp` turns an
  actor's phase, carry and values into these bytes and back (`ComputeWirePhase`, `ComputeToldCarry`).
- `WritePropsBody`, `ReadProps`: the property payload, by set flag, the writer moving a body past
  254 bytes up two for the wide length. `PropsCarry` is whether a set names anything in any flags
  byte, an exact alpha alone included, and `PropsMoved` which fields two sets differ in, the second
  byte's in bits 8-15 and the third's in bits 16-23. `WritePropsLight` and `ReadPropsLight` are
  one attached light's bytes, and `PropsLightMoved` whether two lights differ in what travels,
  never a definition's look, which GLDEFS holds. `QuantScale` is a scale at
  1/256 in two bytes, `PropsUniformCount` the slots a set mask names, and `PutFloat32` and
  `ReadFloat32` one uniform's or sprite offset's float, the only floats on the wire.

Movers:
- `WriteMover*` (9) and `ReadMover*` (8): the envelope, one per class, and on the write side the
  whole event body with its length byte.
- `ResetAhead`: how far one map-reset count is ahead of another, as a signed 8-bit
  difference, so the comparison survives the count's wrap. Behind is negative, ahead
  positive, the same reset 0, and the byte sets the limit: 127 apart still reads ahead,
  128 reads behind. Both sides of the mover hold use this one copy (`movers.cpp`), and
  the map stamp's comparison in `join_compute.cpp` has the same shape and limit.
- `MoverHeaderBytes`: the envelope's width for a stream version (pre-v28 has no generation).
- `MoverBodyBytes`, `MoverRecordBodyBytes`: a body's length by class and flags, walked for a
  polyobject; 0 refuses the record.
- `PolyHeaderBytes`, `PolyEntryBytes`, `MoverPolyBodyBytes`: a polyobject body's header, one action,
  and the walked body, each in the map's frame.
- `MoverPlanes`, `RecordPlanes`: the planes a class moves, and those one record speaks for.
- `MoverClassTracked`: the classes whose legacy state a gating server stops.

Cosmetic events:
- `CosWrite*` (2), `CosReadGeneric` and `CosReadBlood`: generic and blood or splatter bodies.
- `CosRead8`, `CosRead16`, `CosRead32`, `CosReadPos`, `CosClamp`, `CosScale`: the readers' cursor
  reads (a position in its axis's width among them), clamp and shift-safe scale.
  `SNAP_COSE_GENERIC_MAX` is the longest generic body in any frame.

## Rules that must hold

- **Every position is in the map's frame.** Each writer and reader of a position takes the frame
  after its buffer pointer, and each field keeps its own rounding: POS, POSZ and the branch event
  round, the cosmetic events and the point sound floor, and the local block and polyobject x/y and
  targets are 16.16. The origin is whole units, so rounding commutes with it. Out of the frame a
  value clamps and is counted, never wraps. Mover planes and polyobject distances and speeds stay
  absolute.
- **Origin arithmetic is defined for any origin.** `PosRel` and `PosAbs` wrap through `DWORD`, and
  `OriginFixed` multiplies rather than shifts, since a file or a command can carry any origin and
  signed overflow or a negative shift is undefined.
- **The quantizers are 16.16 whatever `fixed_t` is wide.** This engine's `fixed_t` is 48.16 in 64
  bits, so every shift and product here is written to hold at that width; a value out of a frame
  clamps rather than truncating into it.
- **A length is a function of the frame.** Every length function that covers a position takes the
  map's frame (`EventBytes`, the group lengths, `PolyEntryBytes`, `MoverPolyBodyBytes`), so a reader
  cannot size a record in one frame and read it in another. The buffer constants
  (`SNAP_MAX_RECORD_BYTES`, `SNAP_COSE_GENERIC_MAX`) take the widest frame; a budget test takes the
  map's (`RecordBytesMax`), or a narrow map would stop short.
- **The checksum ignores a narrow value's high half.** `StateChecksum` mixes in a position's high 16
  bits only when they are not its sign extension, so a narrow map's checksums are those of the
  frameless format; the tests pin them.
- **One definition.** A field list, a size or a predicate exists here once. `DiffMask` and
  `StateChecksum` cover the same fields; a field in one and not the other is a defect either way.
  `MergeGroups` goes through the codec rather than a fourth field list.
- **Read the event bit first.** A type's bits overlap the group flags, so a reader that tests groups
  first parses an event as state and misaligns the rest of the payload.
- **A branch event carries its game tic**, the low 16 bits compared as a signed difference, so an
  event applied after a newer record cannot wind the entity back. A game tic, not a frame number:
  under catch-up one frame spans several tics. The wrap, about 31 minutes, is harmless over an
  event's deadline. From v43 a late branch's age dates its state before that tic, its position
  staying at it, as a capture once per `SERVER_Tick` sees the branch after it happened.
  From v45 a dying actor's branch past its chain's head names the head and its age, so a mirror
  can set it where the server did, whose stay `P_ExplodeMissile` cut by up to 3, and from v47
  one left on the branch's own tic too.
- **A psprite record is state on the event escape**, delta'd against a per-player reference and
  re-sent while unacked. It carries the weapon class, since `qstate` resolves against the class that
  owns the state and the two ends disagree about `ReadyWeapon` while a switch is in flight. From v49
  it carries the attack buttons too, state like the rest, so a change of one alone sends it. The
  weapon entering its state again sends one as well, so a frame without one says the state stands,
  and so does a jump told, whose number a client matches to the jump's own command.
- **A property event is state too**, re-sent while unacked and reverted on a lost datagram, which is
  why its payload is whole rather than a diff: a client that missed one must not hold half a set.
- **The local block is sent whole and unquantized.** Nearly every field moves each tic, the
  reconciliation census measures corrections below one unit, and it carries no server gametic, which
  the datagram already does.
- **The render state carries the translation's type and a legacy style index.** Without the type,
  every translated actor draws untranslated; its five bits are asserted against
  `NUM_TRANSLATION_TABLES` in `capture.cpp`. The style is an `ERenderStyle` index, not
  `FRenderStyle::AsDWORD`, whose truncation draws every actor as a black silhouette; a custom style
  falls back to `STYLE_Normal`.
- **The suppression control group is compiled in, by id modulo.** Both ends must agree on its
  membership, which a cvar cannot give (`CVAR_SERVERINFO` does not reach gameplay clients), and a
  range would pick map-load actors, since id order is spawn order.
- **Bounds-check with the reader's length.** `GroupBytes` sizes buffers; checking a record
  against it rejects a valid narrow record that ends a payload. Readers use `GroupBytesRead`.
- **Group order carries length.** APPEAR, HEALTH, TID and FLAGS are the variable groups, RENDER
  between APPEAR and HEALTH and FLAGS last, each sized by its own first bytes. A fifth goes last
  too, or the prefix length stops being a function of the mask and the map's frame.
- **Ids are a gap mod 2^16 from the previous record, the first raw**, and the base restarts at every
  payload. Writers and readers advance the cursor themselves.
- **Enter is declared, never inferred.** `SNAPGRP_ENTER` says a `classId` follows; mask 0 is a
  leave. Every reader masks `SNAP_CLASS_TARGET` off the `classId`.
- **An enter starts from zero on both sides** (`StartEnter`): the client's decode, the server's
  held state its checksum is stamped from, and the believed view an ack folds it into, so a group
  an enter leaves out (HEALTH, unhurt; TID, untagged; FLAGS, at the class's words) is never a
  reused id's previous occupant's.
- **A second-byte bit is the one way to grow the mask.** The writer adds the byte only for a bit
  past the first, so a record that sets none costs nothing; every reader takes the mask through
  `ReadRecordMask` with the stream's version, and refuses a bit it does not know rather than
  guess its length.
- **A mover reader dispatches on class and flags**, never on the length byte, which is for skipping.
  Mover class values and the spare flag bits are append-only; 0x08 is retired and stays unused.
- **Version by meaning.** A change that moves no byte but changes what a field means is a version
  bump. A new fixed-length event type is a break; a new self-describing type or mover class is not.
  Raise `ZSNAP_VERSION_MIN` when an older stream would be misread rather than skipped, and
  re-record the `.zsnap` and `.csnap` fixtures.
- **The datagram's size has 14 bits.** `SNAP_SIZE_MASK` holds any payload `OnSnapshot` takes, and
  the two bits above it mark its frame's first and last datagram (within v52).
- **No engine headers.** Engine values the format restates (effect bits, `TRANSLATION_SHIFT`,
  translation table count) are asserted against the engine where they are captured.
- **Two lost refreshes don't stop a missile.** The server sends a straight flight's place again the
  tic after `SNAP_BALLISTIC_MAX_TICS`, so a client carries one over four of those waits and five
  tics more (`SNAP_BALLISTIC_CARRY_TICS`): two lost take three, and a cut can start the beat over;
  that its default cap is as long is asserted in `entities.cpp`.

## Engine hooks

None: a header of definitions. Its consumers are the module's own files; `p_local.h` includes it for
the polyobject classes' snapshot members, and stock files otherwise take only constants from it
(`cl_main.cpp` the sound flags and mover classes, `sv_commands.cpp` the mover classes and the
`SnapFrame` it sends in SnapJoin, and the mover sources `p_plats.cpp`, `p_ceiling.cpp`,
`p_floor.cpp`, `p_doors.cpp`, `p_pillar.cpp` and `po_man.cpp` their own class values).

## Tests

`format_test.cpp` holds the codec cases as GoogleTest: the quantizers, the map's frame on a nonzero
origin and the checksum's narrow pin, the id codec, the record and event lengths, the group-length
agreement, the record size constants, the mover records, the local block, the event codec and the
cosmetic event codec. In the engine, `fua_snap_selftest` keeps what needs a game binary -- the time
base, and the decode check through the game's own `ApplyDelta` ([selftest.md](selftest.md)) -- and
the reference test decodes the committed recordings through this header byte for byte
([tools.md](tools.md)). The decoder fuzzer drives the readers with mutated input
([fuzz.md](fuzz.md)). `tools/snapshot/csnap2.py --verify` checks the Python readers' group table, id
encoding, event types and mover classes against this header.
