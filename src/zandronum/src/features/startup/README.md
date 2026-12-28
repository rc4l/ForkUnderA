# startup

Keeps the startup window answering and saying what it does while the engine loads, and takes waits out of a launch.

- `computation/startup_compute.h`, tested: when a long step lets the window answer (50 ms) and prints a line about itself (each second), that line, and the CPU clock's rate.
- `zx_startup.{h,cpp}`: `Begin`, `End` and `Beat`, which a loading loop calls for each item. Only Windows has a startup window to keep alive; elsewhere a beat prints its line.

A beat handles window messages without giving the game any input. A request to quit waits for the next printed line, where the engine already leaves from.

## In-engine hooks

- `d_main.cpp`: `Begin` at the top of `D_DoomMain`, `End` before `V_Init2`, then `D_ShowStartupConsole`, which draws the console's text in the game window until the first map is loaded.
- `win32/st_start.cpp`: `FBasicStartupScreen::Progress`, for the textures.
- `thingdef/thingdef_parse.cpp`: `ParseDecorate`, for the actors.
- `v_font.cpp`: `V_InitCustomFonts`, for the fonts.
- `win32/i_input.cpp`: `I_PumpStartupWindow`.
- `win32/i_main.cpp` and `win32/i_system.cpp`: `I_StartCPUClock` when the program starts, read by `CalculateCPUSpeed`, which used to stop the launch for 55 ms.

The IWAD copies a launch no longer reads again are `features/iwad-registry`'s.
