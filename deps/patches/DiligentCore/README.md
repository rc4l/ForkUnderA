# DiligentCore patches

Fixes to `deps/DiligentCore` that upstream does not have yet. `src/zandronum/CMakeLists.txt` applies each `*.patch` here, in name order, at configure time. A patch already in the tree is skipped, so configuring again touches no file and rebuilds nothing.

| patch | what it fixes |
|---|---|
| `0002-vulkan-vsync-off-prefers-immediate.patch` | With vsync off, Vulkan asked for the mailbox present mode first. NVIDIA's mailbox in a fullscreen window still waits for the refresh, so Vulkan stayed at 144 fps on a 144 Hz screen while Direct3D and OpenGL ran uncapped. Vulkan now asks for immediate first, as DXVK does, and falls back to mailbox, then FIFO. |

## Moving DiligentCore to a new commit

1. Reset the submodule first: `git -C deps/DiligentCore checkout -- .`
2. Move it: `git -C deps/DiligentCore checkout <commit>`
3. Configure. A patch that no longer applies stops the configure with its name. Remake it on the new commit, or delete it if upstream has the fix.
