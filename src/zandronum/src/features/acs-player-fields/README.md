# features/acs-player-fields

A player pawn's properties by name through `fua_GetField`/`fua_SetField`, and `fua_HandlePlayer` (24025).
Modder reference: [`docs/modding/acs/Player_fields.html`](../../../../../docs/modding/acs/Player_fields.html).

- **One table.** `ZX_PLAYER_MEMBER_FIELDS` and `ZX_PLAYER_CLASS_FIELDS` (`computation/playerfields_compute.h`)
  list every field once, with its kind, length, access, route and save. The lookup, the reads and writes,
  the savegame block, the late-join update and the wire all walk it; the glue checks at compile time that
  each member holds the kind the table says.
- **Access follows UZDoom's ZScript `PlayerPawn`.** Plain fields are writable, `meta` ones read-only,
  `PlayerFlags` hidden; the fork's movement tuning is per-pawn and writable. `BonusHealth` and
  `MaxPickupHealth` aren't in this engine. `Portrait`, `Slot` and `HexenArmor` are class values here and
  read-only, since only the class menu, the weapon slot setup and the default inventory read them.
  `InvFirst` and `InvSel` are read-only, since the player's client picks the inventory bar's selection.
- **Routes.** `MaxHealth`, `JumpZ`, `ViewHeight`, `MvType`, `RejumpDelay` and `SoundClass` are written
  through their `SetActorProperty` cases, so their checks and sends stay theirs.
- **Online.** The server sends every other write as `SVC2_FUASETPLAYERFIELD`, the field by its place in the
  table: a new member field goes last among the members. A client's own write is refused. A joining
  client gets every sent field that differs from its class's, and the view height, movement model and
  rejump delay a script changed.
- **Saves.** SAVEVER 4565 saves the fields no save held before; an older save's pawn keeps its class's,
  which `PClass::CreateNew` copies.
- **ViewBob, ViewBobSpeed, FlyBob and WaterClimbSpeed** are pawn members now, set by their DECORATE
  properties as defaults; `features/decorate-uzdoom/classprops.h` reads them from the pawn.

## Hooks

- `features/acs-fields/acsfields.cpp`: the fallback once DECORATE's symbols miss.
- `p_acs.cpp`: `fua_HandlePlayer`, and `fua_SetField`'s writer for routed fields.
- `p_user.cpp`: `APlayerPawn::Serialize` calls `Serialize`.
- `sv_main.cpp`: `SERVER_UpdateActorProperties` calls `SendChanged`, and sends the view height to a joiner.
- `cl_main.cpp`: `FuaSetPlayerField::Execute` calls `Apply`.
- `sv_commands.cpp`, `protocolspec/spec.misc.txt`, `network_enums.h`: the command.
- `features/net-replication/actorstate.cpp`: `SendPlayerField`.
- `d_player.h`, `thingdef/thingdef_properties.cpp`, `wadsrc/static/actors/shared/player.txt`: the four
  bob and climb members and their defaults.

## Tests

- `computation/playerfields_compute_test.cpp`: lookup, access, kinds, routes, the save block, the wire
  numbers and checks, and the player check's rules.
- `playerfields_wire_nettest.cpp`: the command's bytes, round trips, a cut packet and unterminated text.
- `fuactl scenarios acsplayerfields`: every field's class value on two classes, writes that show in play,
  refused writes, the player check on a player, a doll, a monster, a morph and a corpse, and a save.
- `fuactl scenarios netacsplayerfields`: a server's writes on the player, an observer and a late joiner,
  the player's prediction using them, and a client's refused write, on legacy and snapshot netcode.
