# statusbar-core

UZDoom's status bar core (`StatusBarCore`, `HUDFont`) under FUA's status bars, so a mod's script status bar derives
from `BaseStatusBar` as it does in UZDoom, and `HUDMessageBase`, the base of every HUD message, which a script message
extends.
- **Provenance:** uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f (`src/common/statusbar/base_sbar.cpp`) · **Class:** PORTABLE (real behavior)
- **Computation:** `computation/statusbarcore_compute` (`ComputeFormatNumber`, `ComputeBarScale`, `ComputeItemBox`,
  `ComputeFullscreenPlace`, `ComputeBarPlace`, `ComputeUseStatusBarClass` and the rest), tested in
  `statusbarcore_compute_test.cpp`.

`DStatusBarCore` keeps UZDoom's layout state: the bar's resolution and scale, the HUD's offsets, alpha and clip. Its
draws go through `DCanvas::DrawTexture` and `Dim`, so they are recorded like every other 2D draw (`features/draw2d`);
its clip is draw2d's script clip. UZDoom's `ST_X`/`ST_Y` are `BarX`/`BarY` here, since FUA's C++ status bars keep
`ST_X`/`ST_Y` for their own placement. The script natives are in `features/zscript/engine/statusbar.cpp`.

FUA draws no rotated graphics and has no `DTA_Color` or vertical flip, so a draw that asks for them draws without.

## Hooks

- `g_shared/sbar.h`: `DBaseStatusBar` derives from `DStatusBarCore`, which holds `RelTop`, the resolutions and
  `CompleteBorder` in its place; `DHUDMessageBase` is the base of `DHUDMessage` and holds the list's `Next` and
  `SBarID`; `RefreshBackground` is public for the script native.
- `g_shared/hudmessages.cpp`: `DHUDMessageBase`, which saves its list fields for a script message alone, and its
  virtuals, each first running a script override.
- `g_shared/shared_sbar.cpp`: each `DBaseStatusBar` virtual a script may override first runs the override
  (`zs::UiOverride`); the message lists hold `DHUDMessageBase`.
- `g_shared/st_hud.cpp`, `mcp_hud.cpp`: walk the message lists as `DHUDMessageBase`, which `dumphud`
  prints as `script <Class>` for a script message.
- `g_shared/sbarinfo.cpp` `CreateStatusBar`: a mod's `StatusBarClass` when its MAPINFO came after every SBARINFO
  (`ComputeUseStatusBarClass`), then its `Init`; `StatusBarOutlivesLevel`, true for that bar.
- `g_game.cpp` `GAME_CheckMode`, `cl_main.cpp` `EndSnapshot`: a script status bar lives for the game, as UZDoom's does,
  and is only attached to the console player again where Zandronum makes its bars anew each level.
- `gi.h`, `gi.cpp`: GameInfo's `StatusBar` and `StatusBarClass`, each with the file that set it.

A status bar draws on each machine from the player it watches, so nothing goes over the wire.
