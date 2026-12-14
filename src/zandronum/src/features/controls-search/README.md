# controls-search

Search rows at the top of Customize Controls and of the Options menu. Typing anywhere in either menu searches.

- Customize Controls narrows its own key list, which a mod's `KEYCONF` sections can make very long.
- The Options menu searches every option menu it leads to, each match under its menu's title: `am_rotate` finds "Rotate automap" under AUTOMAP OPTIONS, `fire` finds the Fire binding. The rows found are the real ones, so a slider moves and a submenu opens from the results.
- Plain text matches anywhere in a row's label or its command or cvar, ignoring case: `weap` finds "Next weapon" and `weapnext`.
- `*` matches any run and `?` any one character, anchored at both ends: `DnD*` finds rows starting with DnD, `*weapon` rows ending in weapon.
- A matching section title keeps its whole section, and a matching menu title its whole menu; matching rows keep their section's title.
- On the search row, Backspace deletes a character, Escape clears the search (a second Escape leaves), and Enter or Down moves into the results. Elsewhere Backspace still unbinds the selected control.
- Nothing moves while typing: the search row stays at the menu's own column, and each found row ends its label there too, or where its own menu puts it when that menu's labels are wider (`ComputeMenuSearchRowIndent`), never by what else is shown.

The Options search walks only menus whose rows act the same anywhere: the stock class and classes that only draw more (`ComputeMenuSearchable`). Menus only a netgame or RCON opens, menus of other classes and the controller menus, which a device change rebuilds, are left out; their links in other menus are still found, and open them as usual.

## Files

- `controlsmenu.cpp` / `.h`: `DFUAControlsMenu`, which runs a private copy of the menu's descriptor holding the fixed top rows, the search row and the rows the search keeps, its subclass `DFUAOptionsSearchMenu`, which keeps rows from every menu it leads to, and the two installs. Rows of other menus are gathered again after anything a row does, since a menu opened from the results may rebuild its rows.
- `computation/controlfilter_compute`: `ComputeControlPatternMatch` and `ComputeControlFilter`, tested.
- `computation/menusearch_compute`: `ComputeMenuWalk`, `ComputeMenuSearchable`, `ComputeMenuSearch` and `ComputeMenuSearchRowIndent`, tested.

## In-engine hooks

- `menu/menudef.cpp` `InitKeySections`: `zx::ControlsSearch_Install` gives `CustomizeControls` its class unless its MENUDEF names one, so a mod that redefines the menu still gets the search.
- `menu/menudef.cpp` `M_CreateMenus`: `zx::OptionsSearch_Install` does the same for `OptionsMenu`.
- `menu/menu.h` `DOptionMenu::RowIndent`, called by `menu/optionmenu.cpp` `DOptionMenu::Drawer` for each row: the search menus place rows one by one.
- `CMakeLists.txt`: `controlsmenu.cpp` is in `add_executable` before `zzautozend.cpp` (it uses `IMPLEMENT_CLASS`).

## Tests

- `tools/fuactl/scenarios/optionssearch.mjs`: in-engine, the Options search finding, changing and returning, Customize Controls staying local, and the search row and kept labels holding still while three queries are typed a key at a time.
