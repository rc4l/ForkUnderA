# mouse-capture

What the game does with the mouse each tic: whether relative motion aims, whether clicks reach the game, and whether the cursor shows. A desktop's SDL holds the mouse whenever the game asks, while a page's pointer lock comes and goes on its own (Escape drops it), and without it SDL reports where the cursor is rather than how it moved.

- `computation/mousecapture_compute.h`: `ComputeMouseCapture`, from whether the game wants the mouse and whether the window holds it, tested.
- `computation/nativemouse_compute.h`: `ComputeWantNativeMouse`, the Win32 backend's grab decision; fullscreen lets go of the mouse once another window is in front, so alt-tab frees the pointer for other monitors, tested.
- `computation/pointermove_compute.h`: `ComputePointerMoved`, whether a `WM_MOUSEMOVE` moved the pointer at all. Windows repeats a move
  in place whenever a window under or over the pointer changes (another program opening one, say), and the menus took each repeat
  as the mouse choosing the row under it, so a still mouse undid the arrow keys; those repeats are dropped, tested.

## In-engine hooks

- `posix/sdl/i_input.cpp`: `I_CheckNativeMouse` follows `ComputeMouseCapture`, held while the host (`posix/sdl/sdlhost.h`) says the window has the mouse, and the event pump reads motion and clicks by it.
- `win32/i_mouse.cpp`: `I_CheckNativeMouse` follows `ComputeWantNativeMouse`.
- `win32/i_input.cpp`: `GUIWndProcHook` posts a `WM_MOUSEMOVE` as `EV_GUI_MouseMove` only when `ComputePointerMoved` says it moved.

## Tests

- `fuactl scenarios menumoverepeat` (Windows): posts one real move over an Options row, moves off it by the arrow keys, then posts the
  same move five times; the chosen row must stay where the keys put it, which the build before fails (the repeats chose the row again).
