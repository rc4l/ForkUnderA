# DiligentCore patches

Fixes to `deps/DiligentCore` that upstream does not have yet. `src/zandronum/CMakeLists.txt` applies each `*.patch` here, in name order, at configure time. A patch already in the tree is skipped, so configuring again touches no file and rebuilds nothing.

| patch | what it fixes |
|---|---|
| `0001-gl-program-cache-keyed-by-bindings.patch` | The OpenGL device linked every separable program again for each pipeline. Its program cache hashed the layout's name pointers, so it never hit. Programs are now keyed by the bindings they get, which also keeps a shared program's bindings right whatever the other stage is. A shader's reflection program is reused instead of thrown away. |
| `0002-vulkan-vsync-off-prefers-immediate.patch` | With vsync off, Vulkan asked for the mailbox present mode first. NVIDIA's mailbox in a fullscreen window still waits for the refresh, so Vulkan stayed at 144 fps on a 144 Hz screen while Direct3D and OpenGL ran uncapped. Vulkan now asks for immediate first, as DXVK does, and falls back to mailbox, then FIFO. |
| `0003-gl-program-binaries.patch` | NVIDIA's OpenGL driver links a program only on the thread that asks for its status, and its disk cache feeds no other process, so a first launch linked hundreds of GLDEFS programs one by one on the main thread. The engine can now hand Diligent a hook (`GLProgramBinaries.h`) that loads a separable program from a kept `glProgramBinary` instead of linking it, and is handed each binary it links. The engine's helper processes make those binaries on a first launch. |

## Moving DiligentCore to a new commit

1. Reset the submodule first: `git -C deps/DiligentCore checkout -- .`
2. Move it: `git -C deps/DiligentCore checkout <commit>`
3. Configure. A patch that no longer applies stops the configure with its name. Remake it on the new commit, or delete it if upstream has the fix.
