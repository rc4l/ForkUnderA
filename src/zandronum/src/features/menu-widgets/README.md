# menu-widgets

What every menu is built from: text boxes, scroll bars, lists that scroll, sliders and the small pictures they are drawn with. A menu that needs one of these uses it from here.

## Text

- `computation/textinput_compute`: a line of text with its caret and selection, and every edit to it.
- `computation/textedit_compute`: what each key does (`EditText`): arrows and words, Home and End, Ctrl+A, copy, cut, paste, undo and redo. `computation/texthistory_compute` is the undo.
- `computation/textbox_compute`: which part of a long text shows, where a click lands, and selecting with the mouse. A click into a box takes all of its text and the next one puts the caret; two in a row take the word, three everything. `computation/doubleclick_compute` tells a double click on a list's row.
- `textbox.h`/`.cpp`: draws a box and takes its events. `TextSurface` is what it is drawn on, so a menu keeps its own scale and colours.
- `computation/codedtext_compute`: splits a text at its colour codes, so the player's name shows each code in grey and what follows in its colour (`TextBoxPlace::codes`).

`menu/menuinput.cpp` `DTextEnterMenu` is the box that opens over another menu's value: text fields, slider numbers, save names, the player's name and freeform fields. Its owner calls `DTextEnterMenu::DrawEntry` where the value is drawn.

## Lists

- `computation/rowlist_compute`: where each row of a list is, the height a row needs for its text box, and the least scroll that shows one.
- `computation/scrollbar_compute`, `computation/scrollview_compute`, `computation/pointerdrag_compute`: a bar's handle, dragging it, and content that is scrolled by pixels.
- `computation/menumotion_compute`: a list closing on where it should be (`StepGlide`) and waiting while the mouse is pressed on it, the rows that pass meanwhile (`ComputeShiftedRows`), and how long a menu counts as in use (`ComputeMenuInUse`).
- `listscroll.h`/`.cpp`: `ListScroll`, an option menu's or the saves list's rows with their bar.
- `scrollglide.h`/`.cpp`: `ScrollGlide`, for a list that keeps its own position and bar, as every one in Play Online does. The position changes at once; the list is drawn and clicked `Shift()` pixels away from it until it gets there.

## Sliders and pictures

- `computation/menuslider_compute`: where a slider's bar, knob and number go, what a typed number means, and the colours a red, green or blue bar shows. Every slider plays its sound once a drag, when it is let go of.
- `menu/colorpickermenu.cpp` and `menu/playermenu.cpp`: the two menus with those bars (`DrawColorSlider`).
- `menupicture.h`/`.cpp`: draws sliders, boxes and the other `fua_` pictures in `wadsrc/static/graphics/`, which a mod replaces by name (`docs/modding/lumps/Menu_pictures.html`).

## Frame rate

- `menurate.h`/`.cpp`: offline menus run at 35 frames a second when nobody touches them, and at full rate for half a second after any input (`MenuInUse`).

## Hooks

- `menu/menu.cpp`: `M_Responder` and `M_Ticker` call `MenuTouched`. `M_PressMenuKey` is a menu key for a menu that reads keys raw.
- `d_net.cpp` `TryRunTics`: `MenuInUse` lifts the wait for the next tic.
- `menu/optionmenu.cpp`, `menu/loadsavemenu.cpp`: a `ListScroll` each.
- `menu/optionmenuitems.h`: sliders and text fields. `menu/playermenu.cpp` and `features/freeform-menu/freeformmenu.cpp`: their text fields.
- `features/server-browser/zx_serverbrowsermenu.cpp` and `features/controls-search/controlsmenu.cpp`: their text boxes, and the browser's bars and a `ScrollGlide` for each of its lists.
- `gi.cpp`: `menuslidercolor`.
- `v_video.h` `ScreenClip` and `DCanvas::SetClip` (`features/draw2d`): rows are cut at the list's edge, and drawn `ClipRect::shift` pixels lower while the list moves.
- `posix/sdl/sdlhost.h`: the clipboard, which a browser page gets from `web/clipboard.js`.
- `src/CMakeLists.txt`: the `.cpp` files here.

## Tests

- `tools/fuactl/scenarios/optionwidgets.mjs`: option menus, sliders, text fields, colour sliders, the player's name, the search and save names.
- `tools/fuactl/scenarios/browserwidgets.mjs`: the online menu's search box and bars.
- `tools/fuactl/scenarios/browserglide.mjs`: its lists on their way to a row, and a press on them meanwhile.
- `tools/web/test/clipboard.test.mjs`: the page's clipboard.
