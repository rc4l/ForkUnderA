# features/frame-limit

`vid_maxfps` and `cl_capfps` held as a frame rate on every renderer and in the browser.

## Why

Measured on 2026-10-21 with the backend drawing alone and vsync off: `vid_maxfps 60` left frames at
0.32 ms, as uncapped, and `cl_capfps 1` did too. The old limiters armed a timer that only the
Windows D3D9 and DirectDraw framebuffers waited on (Linux's semaphore had no waiter, macOS's and the
browser's were empty), and `cl_capfps`'s wait sits in `TryRunTics`, which a frame drawn beside a
game-thread tic never reaches.

## Upstream

UZDoom `9f758b0032` (implement vid_maxfps) and `9f0f659db0` (remove the old implementations),
adapted rather than ported:

- The wait is upstream's `DFrameBuffer::FPSLimit`: sleep to 2 ms before the deadline, then yield
  and look again, just before each present. Each deadline is a period after the last one rather
  than after the last wake, so the rate holds instead of drifting under the limit.
- `vid_maxfps` is clamped as upstream's is (`framelimit.cpp` owns the range), so a value below it reads as its lowest.
- `cl_capfps` limits to `TICRATE` here, where upstream skips the limit for it, because upstream's
  tic wait applies to every frame and ours does not.
- Under vsync a desktop present skips `vid_maxfps`, as upstream's Vulkan backend calls `FPSLimit`
  only with vsync off (`ComputePresentLimitFps`); `cl_capfps` still holds. Measured on a 144 Hz
  screen with PresentMon (2026-12-01): `vid_maxfps 200` under vsync slept up to 4 ms before
  presents vsync already paced, and an independently flipped frame has one refresh to be ready.
- A stepped loop (a browser, `features/mainloop`) cannot wait, so it skips an animation frame
  that is not due yet, counting one within 2 ms of its deadline as due. Its frames keep the
  deadline alone and its present waits for nothing; a present that reset the deadline once made
  every browser frame due, so the limit held nothing there.

`computation/framelimit_compute` holds the decisions on one `FrameLimiter`: which limit applies,
a present's deadline (`ComputePresentDeadline`), the sleep, and a browser frame's turn
(`ComputeSteppedFrame`).

## In-engine hooks

- `framelimit.cpp` declares the one `vid_maxfps`, which `win32/win32video.cpp`,
  `posix/sdl/hardware.cpp` and `posix/cocoa/i_video.mm` each declared with its own timer before.
- Before each present, `WaitBeforePresent`:
  - `features/hwrender/diligent/dgscene.cpp` `PresentFrame`, inside its present phase, so the wait
    counts as present time rather than work;
  - `gl/system/gl_framebuffer.cpp` before `SwapBuffers`;
  - `win32/fb_d3d9.cpp` and `win32/fb_ddraw.cpp` where they waited on the old timer.
- `features/web/webdriver.cpp` `Frame`: `SteppedFrameDue` first, skipping the frame when false.
- `d_net.cpp` `cl_capfps` is a plain cvar, its timer switching gone; `posix/sdl/i_fpslimit.cpp`
  is deleted.
- `frame/limit_wait` times the wait for traces (`fuactl record`).
- `wadsrc/static/menudef.txt`: Video options' "Frame rate limit" (`MaxFps`, upstream's choices and the higher refresh rates).
