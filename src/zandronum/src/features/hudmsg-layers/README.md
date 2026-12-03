# features/hudmsg-layers

HudMessage layers, and a fourth one of ours: `HUDMSG_LAYER_FUA_TOP` (`0x00003000`), drawn after the co-op info
(`HUD_DrawCoopInfo`) and the target's name, and before the scoreboard, medals, chat, menus and console. Without it
a mod's menu drawn with HudMessages had the co-op info's names, health and weapons written over it (DnD's).

- `computation/hudlayer_compute`: which list a type's layer bits put a message on (`ComputeHudLayerOfType`), an
  unknown layer merged into the default (`ComputeHudLayer`), and the two bits a server's message carries the layer
  in each way (`ComputeHudNetLayerBits`, `ComputeHudLayerOfNetType`). The wire already had room for layer 3, so
  the protocol is unchanged; an unknown layer now goes as the default where its bits spilled into visibility's.
- `hudlayers.h`: holds sbar.h's, p_acs.h's and network.h's numbers to the computation's.
- Cost: one more walk of a message list a frame, empty unless a mod uses the layer.
- Elsewhere: a port without the layer draws such a message on the default layer, as an unknown layer always was.

## In-engine hooks

- `g_shared/sbar.h`: `HUDMSGLayer_FuaTop`.
- `g_shared/shared_sbar.cpp`: `DrawTopStuff` draws the layer after `HUD_DrawCoopInfo`; `AttachMessage` merges an
  unknown layer through `ComputeHudLayer`; `Serialize` saves the layer from SAVEVER 4558; its pointer is declared
  for the collector.
- `p_acs.cpp`: an ACS HudMessage's layer through `ComputeHudLayerOfType`.
- `sv_commands.cpp` `SERVERCOMMANDS_PrintHUDMessage` and `cl_main.cpp`'s receive: the layer's bits each way.

## Tests

- `hudlayer_compute_test.cpp`: every layer through the wire, an unknown one as the default without touching the
  visibility bits.
- `tools/fuactl/scenarios/hudtoplayer.mjs`: in a co-op netgame, a box on the layer from a client's clientside script
  and from the server's HudMessageBold comes after the co-op info among the client's 2D draws, and a box on the
  default layer before it. `hudtoplayersave.mjs`: the box is drawn as late after a savegame's round trip.
