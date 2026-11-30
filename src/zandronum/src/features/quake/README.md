# Earthquakes (`QuakeEx`, `A_QuakeEx`, `Radius_Quake`, `A_Quake`)

UZDoom's earthquake (`src/playsim/mapthinkers/a_quake.cpp` at uzdoom@62afe5f0a9): a thinker that shakes the view of everyone
within its tremor radius and, within its damage radius, hurts and pushes players (or every actor with `QF_AFFECTACTORS`).

`QuakeEx` arguments 12 to 18 and `A_QuakeEx`'s matching parameters:

| # | Argument | Default | What it does |
|---|---|---|---|
| 12 | falloff | 0 | the distance past which the shake (and with `QF_DAMAGEFALLOFF` the damage and push) fades to none at the radius |
| 13 | highpoint | 0 | the tic a `QF_SCALEUP`/`QF_SCALEDOWN` quake peaks at |
| 14 | rollIntensity | 0 | a random roll of the view, in degrees |
| 15 | rollWave | 0 | the roll's waves a second under `QF_WAVE` |
| 16 | damageMultiplier | 1 | scales each hit |
| 17 | thrustMultiplier | 0.5 | scales the push; 0 pushes nothing |
| 18 | damage | 0 | each hit's own damage; 0 rolls the hit dice |

Flags past `QF_WAVE`: `QF_3D` (distance in three dimensions), `QF_GROUNDONLY` (only viewers on the ground shake), `QF_AFFECTACTORS`,
`QF_SHAKEONLY` (no damage) and `QF_DAMAGEFALLOFF`.

Fixed beside them: the push was 32,768 times what Hexen and UZDoom give (half the intensity), because the intensity, already fixed point,
was shifted 15 bits further, so a quake with a damage radius threw players at the speed limit.

- `computation/quake_compute.*`: the scaled intensity and high point (`ComputeModIntensity`), `ComputeFalloff`, `ComputeModWave`, a
  viewer's summed shake (`ComputeJiggers`), `ComputeShakesViewer`, `ComputeQuakeDamage`, `ComputeQuakeThrust`, and `SVC_EARTHQUAKE`'s
  layout (`QuakeWire`, `ComputeWriteQuake`, `ComputeReadQuake`, `ComputeWireIntensity`).
- `quake_wire_nettest.cpp`: the layout byte by byte, read back, and a cut packet.

## Hooks

- `g_shared/a_quake.cpp`, `a_sharedglobal.h`: `DEarthquake` holds UZDoom's double fields; `Tick` and `DoQuakeDamage` hit and push,
  `StaticGetQuakes` gives each viewer's falloff, and `Serialize` converts saves older than 4547.
- `r_utility.cpp`: the summed shake moves the eye as before and rolls the view (`viewquakeroll`), which `features/viewsetup` adds to
  the camera's roll for GL and the backend alike.
- `p_acs.cpp` (`ACSF_QuakeEx`), `thingdef/thingdef_codeptr.cpp` (`A_QuakeEx`, `A_Quake`), `wadsrc` `actor.txt` and `constants.txt`.
- `sv_commands.cpp`, `cl_main.cpp`: `SVC_EARTHQUAKE` sends the sound after the centre's net id, then the layout; a client's quake
  shakes and rolls as the server's, without damage.
- `namedef.h`: `NAME_Quake`, the hits' damage type.
- `mcp_rpc.cpp`: `world.quakes`, each running quake's fields and the roll the last view took (`features/mcp-bridge`'s `ComputeQuakeRowJson`).

## Tests

- `fuactl scenarios acsquake`: a quake holds QuakeEx's 19 arguments, `Radius_Quake`'s push gives UZDoom's speeds (`--uzdoom` runs
  UZDoom on the same wad), `QF_AFFECTACTORS` kills a barrel while a plain or `QF_SHAKEONLY` quake hurts none, and the roll turns the
  view only while it runs. The build before this threw the player 974 units and knew none of the new arguments.
- `fuactl scenarios netacsquake`: every client holds the server's quake field by field; `fua_debug_netdrop=217` drops `SVC_EARTHQUAKE`
  and fails each client.

Not yet UZDoom's: its relative offsets follow the view's pitch, where ours move the eye along its angle and the Z offset stays absolute.
