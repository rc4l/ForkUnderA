# features/acs-keyinput

CLIENTSIDE ACS scripts read the keys pressed on the machine they run on, the way UZDoom's `InputProcess` event
handlers do, and can keep keys from the player's bindings. A script that wants a key to change the game sends it to
the server with `RequestScriptPuke`, as a UZDoom handler sends a network event.

| Function | Number | Does |
|---|---|---|
| `fua_KeyEventCount()` | 24130 | the key events this tic, in order |
| `fua_KeyEvent(index, field)` | 24131 | an event's `FUA_KEV_TYPE` (`FUA_KEY_DOWN` 1, `FUA_KEY_UP` 2) or `FUA_KEV_KEY` (its key code) |
| `fua_KeyHeld(key)` | 24132 | whether the key is down |
| `fua_CaptureKeys(mode)` | 24133 | `FUA_KEYS_PASS` 0, `FUA_KEYS_LISTED` 1 or `FUA_KEYS_ALL` 2; returns the mode before |
| `fua_CaptureKey(key, captured)` | 24134 | lists a key for `FUA_KEYS_LISTED`; returns whether it was listed |
| `fua_KeyName(key)` | 24135 | the key's name as `bind` writes it (`"w"`, `"mouse1"`, `"#N"` for one without) |
| `fua_KeyFromName(name)` | 24136 | the key a name means, 0 for none |
| `fua_KeyForCommand(command [, nth])` | 24137 | the first (or second, `nth` 1) key bound to a command, 0 for none |
| `fua_SetUiMode(flags)` | 24138 | `FUA_UI_OFF` 0, `FUA_UI_KEYS` 1, with `FUA_UI_MOUSE` 2 and `FUA_UI_MODKEYS` 4, or `FUA_UI_POINTER` 8 alone; returns the mode before |
| `fua_UiCursor(axis)` | 24139 | the cursor's x (0) or y (1) as this tic saw it, fixed 0.0 to 1.0 across the screen |
| `fua_SetUiCursorFrame(index, texture, tics)` | 24140 | lists frame 0-15 of the mode's own pointer, `tics` at 35 a second (0 ends the list); 1 when stored |
| `fua_SetUiCursor(frames, height, hotx, hoty)` | 24141 | applies the first `frames` listed, `height` (fixed) the fraction of the screen's height the image fills, 0 its own size; 0 frames gives the engine's pointer back; returns the frames applied |

A UI mode is UZDoom's `IsUiProcessor` (and `RequireMouse` with `FUA_UI_MOUSE`): the platform sends GUI events, which
reach only the script, so the player stands still and the view stops turning. Events then also come as
`FUA_KEY_REPEAT` 3, `FUA_KEY_CHAR` 4 (`FUA_KEV_KEY` the character) and `FUA_MOUSE_MOVE` 5, each with `FUA_KEV_X` 2,
`FUA_KEV_Y` 3 (the cursor) and `FUA_KEV_MODS` 4 (`FUA_MOD_SHIFT` 1, `_CTRL` 2, `_ALT` 4, `_META` 8).

- `computation/keyinput_compute`: `KeyInputState` (the events waiting, the ones the tic took, held keys, capture
  and which way each key's down went), `ComputeKeyCall` (the five numeric functions, nothing for a script not
  allowed), and the rules: CLIENTSIDE scripts only and never on the server, Escape and the console's key never
  captured, capture only in a level, the console, a menu or chat letting go of every held key.
- `keyinput.cpp`: one state behind a mutex, since events arrive on the main thread and scripts may run on the game
  thread; `fua_KeyForCommand` asks the main thread for the bindings.
- Every machine reads only its own keys: nothing goes over the network and the server reads 0. A non-CLIENTSIDE
  script reads 0 even offline, so a mod works the same offline as online and demos play back. A script calling
  them where it may not gets one console warning a level.
- A tic sees the events since the last tic that ran (up to 64; more are dropped), and held keys as of its start.
  A key's up goes where its down went, so capture turned on or off while a key is held never leaves a binding
  stuck. Each level's setup turns capture off.
- Captured keys still reach scripts; they never reach the bindings, the automap or the status bar.
- In a UI mode each key comes by the code the raw stream and the bindings use: the platform posts it as a GUI key
  past `kGuiKeyBase` (`PostUiKey`; Windows reads it from the scan code, `ComputeWinKey`), so the numpad's keys come
  apart from the digits and Insert, Pause and Num Lock come at all. Other GUI keys are turned back into those codes
  (`ComputeGuiKey`), mouse buttons
  and the wheel into their keys, and moves fold together so they cannot fill a tic; without `FUA_UI_MOUSE` the mouse reaches no one, as Windows
  already sends nothing for it. Escape and the console's key go
  on to the menu and bindings as raw keys, so the menu and console still open; the mode waits under them. Turning
  the mode on or off, or a level's setup ending it, lets go of every held key.
- With `FUA_UI_MODKEYS`, Shift, Ctrl and Alt on their own come as `FUA_KEY_DOWN` and `FUA_KEY_UP`, `FUA_KEV_KEY`
  the key `fua_KeyFromName` gives for `"shift"`, `"rshift"`, `"ctrl"`, `"rctrl"`, `"alt"` or `"ralt"`, and
  `FUA_KEV_MODS` the state after the change. Their auto-repeats are dropped. The platform sends them as GUI keys
  (`PostUiKey`, codes past `kGuiKeyBase`) only while such a mode wants the keys, so the engine's menus,
  console and chat never see them. AltGr comes as left Ctrl with right Alt; Cocoa reports the left keys only.
  Dropping the flag, the window losing focus (Alt+Tab), and everything that lets go of held keys above let go
  of them too.
- An older build keeps only the bits it knows, so a script tells whether `FUA_UI_MODKEYS` was taken from a
  second `fua_SetUiMode` call: the mode before it returns includes 4 only on a build that has the flag.

A `FUA_UI_MOUSE` mode's own pointer (`computation/uicursor_compute`, `uicursor.cpp`):

- Each frame's texture is scaled nearest to its size on screen, the longest side at most 128 pixels, the hot spot
  with it, and becomes an OS cursor once when applied or when the screen's height changes, never each frame;
  truecolour with alpha (Windows `CreateIconIndirect` from a 32-bit DIB, an SDL colour cursor, an `NSCursor`).
- It animates on real time at 35 tics a second, so also while the game is paused, and swaps the built cursors.
- It shows only while its mode holds the cursor and the window has focus: the menu, console or chat over the mode,
  focus leaving, or the mode ending or dropping `FUA_UI_MOUSE` bring the engine's pointer back at once (`vid_cursor`'s,
  never written). The mode ending frees them; a level's setup ends the mode.
- A texture no wad has leaves the engine's pointer, with one console warning each apply. `fua_uicursor` (diagnostics
  builds) prints "uicursor shown frame frames width height".

`FUA_UI_POINTER`, the pointer alone (`computation/uipointer_compute`, `uipointer.cpp`):

- GUI capture stays off, so keys, buttons and the wheel stay raw and a button held across the switch comes up once.
  Mouse movement turns no view while a mode takes it (`HoldsView`, in `D_PostEvent` and `OfferEvent`).
- The mouse stays grabbed, so its buttons keep their one stream; the platform stops centring the pointer, shows it, keeps
  it in the window (`ClipCursor`, `SDL_SetWindowGrab`, a clamp on macOS) and reads it once a pump (`PumpUiPointer`).
  DirectInput's mouse is non-exclusive meanwhile. Motion queued before the mode ended is dropped (`SkipMotion`).
- Each mode turned on is a session (`PointerSession`): a new one starts in the middle, the same one goes on where it was
  after a menu, the console, chat or lost focus. Ending it puts the desktop's pointer back where it was.
- The other flags win over it, and Wayland, the browser and `use_mouse 0` drop it (`SetPointerAllowed`).

`fua_uicursor_speed` (0.25 to 4.0, saved, "Pointer speed in mod menus") scales the pointer while a script's mode holds it:

- Each move message asks where the pointer is now, moves it on from where it was last put by the way times the speed with
  the remainder kept (`PointerTrack`), and reads back where it landed, so an echo or a second queued move is no way.
- At 1.0 a move costs one compare. The desktop's own setting is never written.
- Where the pointer can't be placed it keeps the desktop's speed, with one console line.
- `fua_uipointer` (diagnostics builds) prints "uipointer held x y width height faked"; `fake 1` puts a stand-in for the
  system's pointer, since a hidden desktop has none, and `move dx dy` moves that.

## In-engine hooks

- `g_game.cpp` `G_Responder`: `OfferEvent` before the player, status bar, automap and bindings responders.
- `d_main.cpp` `D_ProcessEvents`: `NoteGameHasKeys`, which also passes on whether the window has focus and updates the script's pointer.
- `p_tick.cpp` `P_Ticker`: `TakeForTic`, past the pause check, off the server.
- `p_setup.cpp` `P_SetupLevel`: `Reset`.
- `p_acs.cpp`: `ACSF_fua_Key*`, `ACSF_fua_Capture*`, `ACSF_fua_SetUiMode`, `ACSF_fua_UiCursor` and `ACSF_fua_SetUiCursor*`; `features/acs-argcount`
  knows their arguments.
- `win32/i_input.cpp`, `posix/sdl/i_input.cpp`, `posix/cocoa/i_input.mm` `I_CheckGUICapture`: `WantsGui` turns GUI
  capture on (win32 also lets go of held mouse buttons, whose ups it would swallow).
- `win32/i_input.cpp` `GUIWndProcHook`, `posix/sdl/i_input.cpp` `MessagePump`, `posix/cocoa/i_input.mm`
  `ProcessKeyboardEventInMenu` and `ProcessKeyboardFlagsEvent`: `PostUiKey` for each key in a GUI capture.
- `mcp_rpc.cpp` `input.event`: `data3`, a GUI event's `GKM_` bits, and `x` and `y`, a mouse move's way.
- `d_main.cpp` `D_PostEvent`: `HoldsView` keeps mouse movement from the view.
- `win32/i_mouse.cpp`, `win32/i_input.cpp`, `posix/sdl/i_input.cpp`, `posix/cocoa/i_input.mm`: `HoldUiPointer` where the mouse is
  grabbed or let go, `PumpUiPointer` once a pump, `ScaleUiPointer` on a GUI mouse message, and the `I_*UiPointer*` functions.
- `win32/i_system.cpp`, `posix/sdl/i_system.cpp`, `posix/cocoa/i_video.mm`: `I_CreateUiCursor`, `I_DestroyUiCursor`,
  `I_ShowUiCursor`; win32's `WM_SETCURSOR` and `SetCursorState` show it through `I_WindowCursor`, and `I_ShowUiCursor`
  sets it only while `CursorState` shows the cursor.
- `win32/i_mouse.cpp` `I_CheckNativeMouse`, the SDL and Cocoa native-mouse checks: `NativeMouseGui` and `WantsCursor`
  keep the mouse grabbed in a UI mode unless it asked for the cursor; `features/mouse-capture` takes `scriptCursor`.
- `menu/menu.cpp` `M_Responder`: a left click opens the menu only when no UI mode holds the mouse.

## Tests

- `keyinput_compute_test.cpp`: the events a tic sees, held keys, capture and where an up goes, the keyboard taken,
  a level's reset, names, bound keys, and which scripts may call; GUI keys and mouse events as a script's events,
  UI modes, the cursor, the native mouse, and modifier keys on their own.
- `uicursor_compute_test.cpp`: the pointer's frame timing, size, hot spot, scaling, when it shows, and its two calls.
- `uipointer_compute_test.cpp`: the speed's range, remainders, echoes and queued moves, the window's edge, and when a hold
  starts, resumes and ends.
- `tools/fuactl/scenarios/uipointer.mjs`: offline, the pointer twice as far at speed 2 and the desktop's way at 1 and in an
  engine menu; offline and on a client, `FUA_UI_POINTER` under a walking, firing player, with held and captured buttons,
  the menu and console over it, and the pointer put back as it ends.
- `tools/fuactl/scenarios/keyinput.mjs`: offline, a CLIENTSIDE script sees pressed keys and held ones, a
  non-CLIENTSIDE one reads 0, capture keeps a bound key's command from running, and a menu lets go of a held key;
  online, a client's CLIENTSIDE script reads its keys and sends one to the server with `RequestScriptPuke`, and the
  server's script reads 0.
- `tools/fuactl/scenarios/keyui.mjs`: offline, a UI mode's script gets GUI keys, typing, repeats, the cursor, mouse
  buttons and the wheel, Escape and the console's key still open the menu and console, and a non-CLIENTSIDE script
  can't turn a mode on, and with `FUA_UI_MODKEYS` Shift, Ctrl and Alt posted to the window arrive on their own and Alt
  lets go as focus leaves; online, a client's typed character reaches the server's NET script.
- `tools/fuactl/scenarios/uicursor.mjs`: offline, a script's two frames built at an eighth of the screen's height and
  animating, the engine's pointer back under the console and without focus, a missing texture, the mode ending, and
  a script that is not CLIENTSIDE.
