# autocompat

UZDoom's `sv_autocompat` and the two compat flags it brought with it, `compat_emulatemikoportals` and
`compat_transfersecret`.

- `sv_autocompat` turns on what Doom maps expect without a compat flag. It is on by default, as in UZDoom, and
  configs saved with the old default off take the new one once (features/config-migrate, version 7):
  - missiles use a thing's negative `ProjectilePassHeight` (`compat_missileclip`) on a Doom-format map in Doom or
    Chex, so a rocket flies over a lamp or a column;
  - in Doom, Boom's special transfers carry the model sector's secret (`compat_transfersecret`).
  It is a server cvar sent to clients (features/net-session/syncedcvars), since they predict movement and missiles.
- `compat_transfersecret`: the floor changers (`Floor_RaiseByValueTxTy`, `Floor_TransferTrigger`,
  `Floor_TransferNumeric`) give the target the model's secret as well as its type; a target keeps its own secret
  either way. Doom only. The generalized floor changers do not carry it, as in UZDoom.
- `compat_emulatemikoportals`: an actor below -32768 lands at its sector's ceiling, as vanilla's 16.16 height
  wrapped; mikoportal maps drop the player back in from above this way.

Both flags are in compatmode's presets and COMPLVL's sets where UZDoom has them, in the per-map compatibility
table, and in the compatibility menu; `compat_emulatemikoportals` is also a MAPINFO key, as in UZDoom.

UZDoom also applies the missile rule in `P_TestMobjZ`, inside its rework of that function (uzdoom@878c5f0857),
which is not ported; here it applies in `PIT_CheckThing` alone.

## Computation

- `autocompat_compute`: the missile and secret rules, a transfer's resulting special, and the mikoportal wrap.

## In-engine hooks

- `autocompat.cpp`: `sv_autocompat` and the glue reading the compat flags, game and map format.
- `p_map.cpp` `PIT_CheckThing`: `MissileShouldClip`.
- `p_floor.cpp` `EV_DoFloor` (raise and change) and `EV_DoChange` (trigger and numeric): `TransferredSpecial`.
- `p_mobj.cpp` `P_ZMovement`: `MikoportalWraps` after the height moves.
- `doomdef.h`: `COMPATF2_EMULATEMIKOPORTALS` (1 << 19) and `COMPATF2_TRANSFERSECRET` (1 << 21), UZDoom's bits.
- `d_main.cpp`: the two `compat_` cvars and the compatmode presets; `g_mapinfo.cpp`: the MAPINFO key and COMPLVL;
  `compatibility.cpp`: the per-map table; `wadsrc/static/menudef.txt`: the menu.

## Tests

- Unit: `computation/autocompat_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/autocompat.mjs` (secrets taken through each transfer line, a rocket and a lamp on
  Doom-format and UDMF maps, a medikit falling past -32768) with `--uzdoom`; `netautocompat.mjs` hosts the rocket
  with clients, changing the cvar and adding a late joiner.
