# features/textscale

Scaled text (HudMessages without `SetHudSize`, notify and chat lines, Zandronum's HUD text and the scoreboard) is laid out on a virtual screen that is then stretched over the real one. Zandronum sized it only by `con_virtualwidth`/`con_virtualheight` and left `con_scaletext` off, so text stayed 1x at every resolution, while UZDoom scales the same text by the screen (`con_scaletext` 0 follows `uiscale`, 2x at 1920x1080).

`con_scaletext` is now on by default, and a `con_virtualwidth` or `con_virtualheight` of 0 (the default) is automatic: the screen divided by UZDoom's `GetUIScale` with `uiscale` 0, the whole multiple that fits the screen to 640x400. A size the player gives (32 or more) still works as before. Configs saved before these defaults take them once (features/config-migrate, version 8).

`computation/textscale_compute` holds the rules: `ComputeAutoTextScale`, `ComputeTextScaleScreen` (the virtual size and whether text goes through it) and `ComputeVirtualSizeSetting` (a stored size: 0 automatic, at least 32 otherwise).

## In-engine hooks

- `c_console.cpp`: `con_scaletext`, `con_virtualwidth` and `con_virtualheight`'s defaults and clamps, `C_UpdateVirtualScreen` (run at every resize), `C_VirtualWidth`/`C_VirtualHeight`, and the notify line width.
- `g_shared/hudmessages.cpp`, `g_shared/st_hud.cpp`, `chat.cpp`, `v_draw.cpp` (`DTA_UseVirtualScreen`): read the virtual size through `C_VirtualWidth`/`C_VirtualHeight` rather than the cvars.
- `menu/multiplayermenu.cpp` `DTextScalingMenu` and `wadsrc/static/menudef.za` `ZA_TextScaling`: the size slider's 0 is the automatic size.
