# global-header

The tab bar across the top of every menu: Main Menu, Play Online! and, while on a server, Disconnect. Mods restyle it with `FUAHEADR` lumps (`docs/modding/lumps/FUAHEADR.html`).

## Files

- `zx_globalheader.cpp` / `.h`: drawing, keyboard and mouse handling, the menu shift, and loading the style.
- `computation/globalheader_compute`: tab layout, hit tests, key routing.
- `computation/headerreach_compute`: whether Play Online can reach a server list, and its tint.
- `computation/menuaction_compute`: the `fua_PlayOnline` and `fua_Disconnect` menu names (and `fua_Continue`, always hidden), when their items show, where the hidden bar's tabs join
  the main menu, the rows that close a hidden item's gap, and the selection past hidden ones.
- `computation/headerstyle_compute`: the `FUAHEADR` parser (on `features/menu-style`'s lump reader), the card look the prompts and panel menus take from it, the default look, pill colours, pill slices, bar tiles and the metrics a label needs.
- `computation/menuresume_compute`: which section reopening the menus lands on, and when the main menu opens after Disconnect.

## Tests

- `tools/fuactl/scenarios/headerstyle.mjs`: in-engine, a FUAHEADR draws the bar in its colour with its labels, a zoomed BigFont bar
  pushes the menu below it, and a malformed later lump is reported and changes nothing.
- `tools/fuactl/scenarios/headerpictures.mjs`: in-engine, a bar picture, three-slice pill pictures and a tab picture replace the gradients and
  the label, and the bar grows to the picture.
- `tools/fuactl/scenarios/headeractions.mjs`: in-engine, `visible false` draws no bar, its tabs join the stock main menu, a mod's own menu closes
  the rows of its hidden `fua_Continue` and `fua_Disconnect` items, and `fua_PlayOnline` opens the browser.

## In-engine hooks

- `menu/menudef.cpp` (`M_ParseMenuDefs`): `GlobalHeader_LoadStyle`, `GlobalHeader_AddMenuItems` then `GlobalHeader_ShiftMenusDown`, after every MENUDEF.
- `menu/menu.cpp`: `GlobalHeader_Draw` over the menus, key routing through `ComputeHeaderKeyRoute`, mouse moves and
  clicks, and the browser resume on opening; `M_SetMenu` hands the fua_ menu names to `GlobalHeader_RunMenuAction`.
- `d_main.cpp` (`D_RunHandoffWork`): `GlobalHeader_Tick`.
- `menu/listmenu.cpp`, `menu/optionmenu.cpp`, `menu/loadsavemenu.cpp`: the bar's focus and its bottom edge.
- `menu/listmenu.cpp` (`DListMenu::Drawer`, `CheckHotkey`): fua_ action items hidden by `GlobalHeader_HidesMenuItem`, the rows below moved up, and no hotkey
  on a disabled item.
- `menu/menu.h` (`FListMenuItem`): `GetX`, `GetY` and `mFuaShift`, the move a hidden row's gap applies.
