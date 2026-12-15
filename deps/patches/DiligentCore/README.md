# DiligentCore patches

Fixes to `deps/DiligentCore` that upstream does not have yet. `src/zandronum/CMakeLists.txt` applies each `*.patch` here, in name order, at configure time. A patch already in the tree is skipped, so configuring again touches no file and rebuilds nothing.

| patch | what it fixes |
|---|---|
| `0001-gl-program-cache-keyed-by-bindings.patch` | The OpenGL device linked every separable program again for each pipeline. Its program cache hashed the layout's name pointers, so it never hit. Programs are now keyed by the bindings they get, which also keeps a shared program's bindings right whatever the other stage is. A shader's reflection program is reused instead of thrown away. |
| `0002-vulkan-vsync-off-prefers-immediate.patch` | With vsync off, Vulkan asked for the mailbox present mode first. NVIDIA's mailbox in a fullscreen window still waits for the refresh, so Vulkan stayed at 144 fps on a 144 Hz screen while Direct3D and OpenGL ran uncapped. Vulkan now asks for immediate first, as DXVK does, and falls back to mailbox, then FIFO. |
| `0003-gl-program-binaries.patch` | NVIDIA's OpenGL driver links a program only on the thread that asks for its status, and its disk cache feeds no other process, so a first launch linked hundreds of GLDEFS programs one by one on the main thread. The engine can now hand Diligent a hook (`GLProgramBinaries.h`) that loads a separable program from a kept `glProgramBinary` instead of linking it, and is handed each binary it links. The engine's helper processes make those binaries on a first launch. |
| `0004-d3d12-placed-textures.patch` | Direct3D 12 made every texture a committed resource, each with a heap of its own. Drivers make those one at a time however many threads ask, so a level's thousands of textures took seconds (DnD MAP11: 2 s for 14,699). Textures without render-target or depth binding can now be placed in shared heaps (`EngineD3D12CreateInfo::TextureHeapSize`, `TextureHeapPoolD3D12.hpp`), small ones at 4 KB alignment rather than 64 KB. A texture's range is freed with its resource once the GPU is done with it. |

## Moving DiligentCore to a new commit

1. Reset the submodule first: `git -C deps/DiligentCore checkout -- .`
2. Move it: `git -C deps/DiligentCore checkout <commit>`
3. Configure. A patch that no longer applies stops the configure with its name. Remake it on the new commit, or delete it if upstream has the fix.
