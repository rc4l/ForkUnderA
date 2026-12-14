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

## In-engine hooks

- `g_game.cpp` `G_Responder`: `OfferEvent` before the player, status bar, automap and bindings responders.
- `d_main.cpp` `D_ProcessEvents`: `NoteGameHasKeys`.
- `p_tick.cpp` `P_Ticker`: `TakeForTic`, past the pause check, off the server.
- `p_setup.cpp` `P_SetupLevel`: `Reset`.
- `p_acs.cpp`: `ACSF_fua_Key*` and `ACSF_fua_Capture*`; `features/acs-argcount` knows their arguments.

## Tests

- `keyinput_compute_test.cpp`: the events a tic sees, held keys, capture and where an up goes, the keyboard taken,
  a level's reset, names, bound keys, and which scripts may call.
- `tools/fuactl/scenarios/keyinput.mjs`: offline, a CLIENTSIDE script sees pressed keys and held ones, a
  non-CLIENTSIDE one reads 0, capture keeps a bound key's command from running, and a menu lets go of a held key;
  online, a client's CLIENTSIDE script reads its keys and sends one to the server with `RequestScriptPuke`, and the
  server's script reads 0.
