# controls-search

Search rows at the top of Customize Controls and of the Options menu. Typing anywhere in either menu searches.

- A mod puts the same row in an option menu of its own with `fua_Search` in MENUDEF (`docs/modding/lumps/Menu_search.html`). It searches that menu and every option menu it leads to. Our `menudef.txt` uses the word for the two menus above.
- Customize Controls narrows its own key list, which a mod's `KEYCONF` sections can make very long.
- The Options menu searches every option menu it leads to, each match under its menu's title: `am_rotate` finds "Rotate automap" under AUTOMAP OPTIONS, `fire` finds the Fire binding. The rows found are the real ones, so a slider moves and a submenu opens from the results.
- Plain text matches anywhere in a row's label or its command or cvar, ignoring case: `weap` finds "Next weapon" and `weapnext`.
- `*` matches any run and `?` any one character, anchored at both ends: `DnD*` finds rows starting with DnD, `*weapon` rows ending in weapon.
- A matching section title keeps its whole section, and a matching menu title its whole menu; matching rows keep their section's title.
- The search row is a text box (`features/menu-widgets`) with the number of rows found and a cross that clears it. Tab adds the grey letters after the caret (`ComputeSearchCompletion`). Escape clears the search (a second Escape leaves), and Enter or Down moves into the results. Elsewhere Backspace still unbinds the selected control.
- Results sit under their menu's name, underlined, and their section's title, indented, both in `menufontcolor_header`. A row found by its command or cvar alone shows it at the right.
- Nothing moves while typing: the search box stays at the menu's own column, and each found row ends its label there too, or as far right as a long label needs (`ComputeMenuSearchRowIndent`), never by what else is shown.

The Options search walks only menus whose rows act the same anywhere: the stock class and classes that only draw more (`ComputeMenuSearchable`). Menus only a netgame or RCON opens, menus of other classes and the controller menus, which a device change rebuilds, are left out; their links in other menus are still found, and open them as usual.

## Files

- `controlsmenu.cpp` / `.h`: `DFUAControlsMenu`, which runs a private copy of the menu's descriptor holding the fixed top rows, the search row and the rows the search keeps, its subclass `DFUAOptionsSearchMenu`, which keeps rows from every menu it leads to, and the installs. Rows of other menus are gathered again after a row is used, since a menu opened from the results may rebuild its rows.
- `computation/controlfilter_compute`: `ComputeControlPatternMatch`, `ComputeFoundByCommand` and `ComputeControlFilter`, tested.
- `computation/menusearch_compute`: `ComputeMenuWalk`, `ComputeMenuSearchable`, `ComputeMenuSearch`, `ComputeMenuSearchRowIndent`, `ComputeSearchCompletion` and `ComputeSearchSpan`, tested.

## In-engine hooks

- `menu/menudef.cpp` `InitKeySections`: `zx::ControlsSearch_Install` gives `CustomizeControls` its class unless its MENUDEF names one, so a mod that redefines the menu still gets the search.
- `menu/menudef.cpp` `M_CreateMenus`: `zx::OptionsSearch_Install` does the same for `OptionsMenu` and for every menu with `fua_Search`, after all of MENUDEF is read, since a menu with a class can't be redefined by one without.
- `menu/menudef.cpp` `ParseMenuSearch`: `fua_Search`, which sets where the row goes (`mScrollTop`) and that there is one (`mHasSearch`).
- `menu/menu.h` `DOptionMenu::RowIndent`, `RowGap`, `HeadGap` and `DrawRow`, called by `menu/optionmenu.cpp` for each row: the search menus place rows one by one.
- `CMakeLists.txt`: `controlsmenu.cpp` is in `add_executable` before `zzautozend.cpp` (it uses `IMPLEMENT_CLASS`).

## Tests

- `tools/fuactl/scenarios/optionssearch.mjs`: in-engine, the Options search finding, changing and returning, Customize Controls staying local, and the search row and kept labels holding still while three queries are typed a key at a time.
