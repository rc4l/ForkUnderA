# menu-style

How mods restyle the menus this port draws itself. The online menu (the server browser and the join strip) reads
`FUABROWS` lumps (`docs/modding/lumps/FUABROWS.html`); the tab bar in `features/global-header` reads `FUAHEADR`, and the
prompts and panel menus take their card's look from it.

## Files

- `menustyle.cpp` / `.h`: what both styles share: loading the lumps, checking font and colour names, the rounded gradient,
  drawing a picture, and the card look the prompts and panel menus draw.
- `browserstyle.cpp` / `.h`: the online menu's current look, and its fonts, which fall back when they are too tall for the rows, and what its layout leaves out or takes from the main menu.
- `computation/stylelump_compute`: `StyleLumpReader`, the lump grammar both parsers derive from.
- `computation/browserstyle_compute`: the `FUABROWS` parser, the tables of every gradient (`SkinPart`), flat colour (`SkinTint`) and
  text colour (`SkinInk`) with its default, the labels, icons and sounds, which part a control draws in each state, and whose picture a state borrows.
- `computation/skinpicture_compute`: where a bordered picture's nine pieces, a backdrop and an icon land.
- `computation/menupanel_compute`: the shipped card look.
- `features/server-browser/computation/listlayout_compute`: where the list, its columns and the details stand in each `layout`.

A new colour is one enum value and one table row; the parser and the documented defaults follow from the table.

## Tests

- `computation/*_test.cpp`: the grammar, every key, the defaults, the state pickers.
- `tools/fuactl/scenarios/browserstyle.mjs`: in-engine, a `FUABROWS` recolours the panels and the lit tab, a font too tall and a
  malformed later lump are reported, and a link prompt and a panel menu take the tab bar's colours.
- `tools/fuactl/scenarios/browserpictures.mjs`: in-engine, a backdrop, a bordered panel at its own edge size, a borrowed tab picture, a title and a
  cursor picture are drawn, a tab is reworded, and a missing picture and sound are reported.
- `tools/fuactl/scenarios/browsericons.mjs`: in-engine, a locked server's row draws its icons and picture, and JOIN its picture and words.
- `tools/fuactl/scenarios/browserlayouts.mjs`: in-engine, `stacked` and `classic` put the details under a full-width list, with the lump's row height, or
  without panels, in the big font and with the main menu's cursor.
- `tools/fuactl/scenarios/menusamples.mjs`: in-engine, each sample pack of `docs/modding/lumps/Online_menu_samples.html` draws its pictures and reports nothing.
- `tools/fuactl/test/browserstyle.test.mjs`: the scenario's judge, and the docs page's defaults held to the C++ tables.

## In-engine hooks

- `menu/menudef.cpp` (`M_ParseMenuDefs`): `BrowserStyle_Load`, after `GlobalHeader_LoadStyle`.
- `features/global-header/zx_globalheader.cpp`: draws its pictures with `FindStylePicture` and `DrawStylePicture`.
- `menu/messagebox.cpp` (`DOpenURLMenu::Drawer`) and `features/panel-menu/panelmenu.cpp`: draw `GetMenuPanelLook`.
- `features/server-browser/zx_serverbrowsermenu.cpp` and `zx_joinserver.cpp`: every colour and font they draw with.
- `features/menu-focus/zx_focusglow.cpp`: the focus glow takes a tint.
