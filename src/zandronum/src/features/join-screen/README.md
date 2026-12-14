# join-screen

A loading screen while joining a server, in place of the bare full console. It shows the joined mod's title page (`gameinfo.TitlePage`) with the download strip along the top, which carries the stage and fills as the join goes on, so a join looks like the download before it. The key hint sits in a matching strip along the bottom.

| Stage | Shown while | Says |
|---|---|---|
| Loading files | a browser join is in flight but no connect has started (the frame JOIN is pressed in, which stays on screen through the WAD reload) | Loading files for *server* |
| Connecting | `CTS_ATTEMPTINGCONNECTION` | Connecting to *server* |
| Authenticating | `CTS_ATTEMPTINGAUTHENTICATION` | Verifying the map with *server* |
| Receiving | `CTS_REQUESTINGSNAPSHOT` / `CTS_RECEIVINGSNAPSHOT` | Receiving the game from *server* |

A refused or dropped connect is back to `CTS_DISCONNECTED`, so the console shows the reason. A connect whose server says nothing for 15 seconds ends the same way (`StepJoinSilence` in `zx_joinserver.cpp`), and a browser join then lands back in the browser with the reason. The console key swaps the screen for the console and back, and Escape still opens the menu over it. `fua_joinscreen 0` turns it off.

The reload itself cannot be drawn: the restart rebuilds textures and fonts before anything can use them. So the frame drawn as the join starts is what stays up meanwhile, since a restart is only thrown at the top of the next frame (`D_RunFrame`).

## Files

- `joinscreen.cpp` / `.h`: `JoinScreen_Draw`, `JoinScreen_TogglePeek` and `fua_joinscreen`.
- `computation/joinscreen_compute`: the stage, status line and bar fill, tested.

## In-engine hooks

- `d_main.cpp` `D_Display`: the full-console branch draws the join screen instead of the console when it is up. The normal path draws it under the console and menu, which covers the frame a browser join starts in.
- `c_console.cpp` `C_ToggleConsole`: while the console cannot close mid-connect, the key toggles `JoinScreen_TogglePeek` instead.
- `features/server-browser/zx_joinserver.{h,cpp}`: `JoiningServerName`, the browser's name for the server being joined, and `DrawStatusStrip`, the download strip with the stage's words in it.
- `CMakeLists.txt`: `joinscreen.cpp` in `add_executable` (it defines a CVAR).
