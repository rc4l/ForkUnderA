# features/hud-hidden

`fua_SetHudHidden(int parts)` (ACS function 24080): a script hides parts of the engine's own HUD on the machine
it runs on, so a menu drawn with HudMessages has no co-op info or target name over it. It returns the parts
hidden before the call.

| Part | Value | Hides |
|---|---|---|
| `FUA_HUD_COOPINFO` | 1 | the teammates' names, health, armour and weapons (`HUD_DrawCoopInfo`) |
| `FUA_HUD_TARGETNAME` | 2 | the name and details of what is under the crosshair, and one still fading out |

- `computation/hudhidden_compute`: the parts a call leaves hidden, bits no part has yet dropped, and none on a
  server, which has no HUD.
- `hudhidden.cpp`: the machine's hidden parts, an atomic since scripts set it on the game thread and the HUD
  may read it on the main thread.
- Local only: nothing goes over the network. It never sticks: every level's setup (a map change, a new game, a
  savegame's load, a client's connect) shows every part again, and savegames don't keep it. It only hides:
  `cl_drawcoopinfo` and `sv_nocoopinfo` still turn the co-op info off.
- Cost: one relaxed atomic load per part a frame.

## In-engine hooks

- `p_acs.cpp`: `ACSF_fua_SetHudHidden` calls `SetHidden`; `features/acs-argcount` knows its one argument.
- `g_shared/st_hud.cpp`: `HUD_DrawCoopInfo` returns early while the co-op info is hidden; `HUD_DrawTargetName`
  finds no target and takes down the `PNAM` message while the name is hidden.
- `p_setup.cpp` `P_SetupLevel`: `Reset`.

## Tests

- `hudhidden_compute_test.cpp`: the parts, unknown bits, a server.
- `tools/fuactl/scenarios/hudhidden.mjs`: in a co-op netgame, the co-op info is hidden on the client whose
  script called it and still drawn on the other's, both parts come back when the script shows them, and a map
  change shows them again.
