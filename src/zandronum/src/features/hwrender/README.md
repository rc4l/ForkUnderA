# features/hwrender

The Diligent backend, the engine's only renderer (Vulkan, OpenGL, Direct3D 12 and 11 on Windows, or WebGPU in a browser), and the pure
`computation/` helpers it is built from. `diligent/` holds the backend itself; `backendonly.h` is the
Diligent-free interface the engine and the other features call it through.

The player's view is framed in the view window as GL's `SetViewport` frames it (a status bar raises it,
a smaller `screenblocks` shrinks it): `computation/backendview_compute`'s `ComputeViewWindowViewport` is
GL's viewport, and `ComputeNdcWindow`/`ComputeApplyNdcWindow` fold it into the projection `BuildMVP`
makes, so the target stays whole and every pass that reads `gl_FragCoord` against the MVP stays in step.
Scenario `viewwindow`.

Its shape is the view's lens, `features/viewsetup`'s `CurrentView()` (`fov`, `ratio`, `fovRatio`), as GL's
`SetProjection` takes it, never the frame's own width over height: `ComputeCameraLens` picks it unless a
camera texture or the save picture overrides it. A forced aspect ratio (`vid_aspect`) is then stretched
across the window as GL stretches it, and the walks' frustum, seeded from the same ratio, covers the
picture; framed from the frame's shape, the screen's edges past the walk drew sky.

## A launch

Every client build draws with the backend alone. The API is `vid_backend` (the video mode menu's Renderer,
"Vulkan (Recommended)", "OpenGL", "Direct3D 12" or "Direct3D 11", read at startup), with `-vulkan`, `-opengl`,
`-d3d12` and `-d3d11` overriding it for one launch
(`computation/backendchoice_compute`); the retired GL (Legacy) value 0 and `-gl` read as OpenGL.
`ComputeVidBackendFor` keeps it to what the build can honour: a browser's build, whose only renderer is WebGPU,
always reads WebGPU, and `vid_backend_choosable` is false there, which greys the menu's Renderer out. The
value the renderer was chosen from is kept in `vid_backend_launched`, and the menu's `RestartOption` row says beside
its value that the game must restart once the two differ (`menu/restartnote_compute`). When
the chosen API's device does not start, the launch says why on the console and tries the build's others in turn
(Vulkan, OpenGL, Direct3D 12, then Direct3D 11), and stops with "No renderer could start" when none does (`BackendDeviceStarts`,
`ComputeFallbackApis`). The dev-mode `fua_dev_fail_apis` (switch names, as `vulkan,d3d12`) and `fua_dev_opengl_version`
make devices pretend they cannot start, set in the ini before video starts, and `dumprenderer`'s `backend_apis_built`
names the build's APIs, so scenario `devicefallback` walks every step of the chain on any machine.
`I_CreateRenderer` installs `features/frame`'s `FBackendRenderer` (`features/frame/backendrenderer.cpp`), whose
`RenderView` is `RenderPlayerView`. Each platform's video keeps the window and modes and makes
`DiligentFrameBuffer` (`backendvideo.cpp`, over that platform's frame buffer); the backend draws into a child of
the engine's window on Windows, the engine's own SDL window, or Cocoa's CAMetalLayer content view. The frame
buffer holds the 2D draws recorded through `features/draw2d`, the palette and gamma from `features/display`,
`screenshot` read back from the frame, and every frame presented from its `Update` by `PresentBackendOnly`, with
the world only under a frame that drew a view of it (the title, menus and console otherwise). An unfocused
window is not presented to, but its level still sets up. `backendonly.h` is the Diligent-free interface between
them, and `dumprenderer` says which API drew. Its frames are the instant replay's stream, the menus' included
(`PresentFrame` records every presented frame).
With `fua_wipe_trace 1`, `PresentFrame` also reads each frame back for `features/wipe`'s trace, which
`fua_wipe_report` turns into each wipe's frames and how far each sits from the pictures before and after
(scenario `wipe`).

On Vulkan each shader's SPIR-V is kept on disk under the cache path's `vulkan` folder, a folder per build
(`ComputeSpirvAsk`, `shaderbytecode_compute`), so a later launch skips glslang: a batch's kept shaders are made
on every core, as Diligent reflects one made from SPIR-V on the calling thread, and a shader compiled in the
background has its SPIR-V written a few files a frame once it is ready (`KeepSettledSpirv`, `ComputeKeepSettled`).
The dev-mode `fua_dg_spirv_cache 0` compiles every one again, for timing a launch against.

## The backend on OpenGL

On Windows the same backend also runs on OpenGL. The player picks it as the menu's "OpenGL" or the welcome
dialog's radio (`vid_backend 3`), or one launch picks it with `-opengl`. `fuactl play --opengl` starts one.
`ComputeBackendApi` chooses the API, and `dgdevice_gl.cpp` makes the device. Every feature of the backend
draws on it.

- **Starting.** A GL context belongs to one window, so the device and its swapchain are made together on
  the backend's window once that window exists. Before that, at launch, `Fua_ProbeOpenGL` opens a
  throwaway context. `ComputeOpenGLUsable` needs GL 4.3, for storage buffers, and glClipControl, for
  Vulkan's [0,1] depth. A machine without them has no OpenGL device; if Vulkan cannot start either, the
  launch stops with "No renderer could start".
  The swapchain is never remade: vsync is set as each frame's present interval.
- **Shaders.** The backend's shaders are written in Vulkan's GLSL. `dgglsl.cpp` compiles each one to
  SPIR-V with glslang, as the Vulkan device does, then writes it back out as GL's GLSL with SPIRV-Cross.
  Each texture's sampler is combined under the texture's own name (`ComputeCombinedSamplerName`), so
  every binding keeps the name it is set by. Every shader gets `ComputeApiShaderDefines`, so the rare
  line that only one API needs is kept in the one source (`#ifdef FUA_API_GL`).
- **First launch.** NVIDIA's driver links a program only on the thread that asks for its status, one at a
  time, and its disk cache never passes one process's links to another running one. So a launch with
  GLDEFS programs no earlier launch kept hands them to helper processes: the exe itself with
  `-fua_glwarm <batch> <begin> <end>` (`glwarm_compute`, `dgwin32.cpp`), hidden, below normal priority,
  in a kill-on-close job so none outlives the engine. Each helper keeps every program's
  `glProgramBinary` under the cache path's `opengl/<driver version and renderer>/` folder
  (`glbinary_compute`), and the engine's GL device loads that instead of linking
  (`deps/patches/DiligentCore/0003-gl-program-binaries.patch`), keeping its own links the same way. Each
  chunk's shaders are compiled in the engine as the chunk ends, two a frame. A level's own GLDEFS shaders
  go first and the level start waits for them alone. `fua_dg_gl_helpers 0` links in the engine instead, and
  `fua_dev_gl_binary_salt` starts a new binary folder, for timing a cold launch.
- **Rows.** A picture lands in memory exactly as it does on Vulkan: row 0 is the top.
  - Diligent's Vulkan device flips every viewport so that NDC +1 is row 0. Its GL device does not, so
    each translated vertex stage flips y itself (`flip_vert_y`).
  - `gl_FragCoord`, texture rows, readbacks, screenshots and the instant replay therefore all match
    Vulkan pixel for pixel.
  - Diligent's GL device counts viewport and scissor rows from the bottom, so `SetViewport` and
    `SetScissor` mirror each rect first (`ComputeApiRows`). A whole target's scissor needs none (`BindTargets`).
  - A GL window shows its row 0 at the bottom, so only the frame's blit onto the window (`kPresentPS`)
    reads the frame upside down.
  - The vertex flip turns every triangle's winding over, so `CreatePipeline` turns every pipeline's
    front face back on GL (`ComputeApiFrontCounterClockwise`). That keeps `gl_FrontFacing`, and the
    normal mapping that reads it, as on Vulkan.
- **Gating.** GL has no descriptor indexing, so materials draw with a binding each, as on WebGPU. It has
  no ray queries, so mirrors use the raster path.
- **Platforms.** Linux needs its SDL window made with a GL context first. A Mac's GL 4.1 has no storage
  buffers, so it is not built there.

What differs between the APIs is one row of `computation/apitraits_compute` (`ComputeApiTraits`): how the
shaders reach the device, which rows a rect counts from, whether materials bind one at a time, whether timer
queries chain, and whether storage buffers are raw. The backend asks `DeviceTraits()`, never which API it is on.

## The backend on Direct3D

Windows builds (`FUA_DIRECT3D`, on with MSVC) also run on Direct3D 12 and 11 (`vid_backend` 4 and 5,
`-d3d12`, `-d3d11`, the welcome dialog's radios, `fuactl play --d3d12`). `dgdevice_d3d.cpp` makes both
devices; each asks for every feature as optional, so a device starts with what the card has.

- **Shaders.** `dgglsl.cpp` compiles each Vulkan GLSL shader to SPIR-V with glslang and writes it out as
  HLSL with SPIRV-Cross. Direct3D 12 compiles that with DXC (shader model 6.0) when `dxcompiler.dll` loads,
  else with FXC (5.1, for the material array); Direct3D 11 always uses FXC (5.0) (`ComputeHlslShaderModel`).
  No registers are written, so Diligent binds every resource by name; storage blocks are renamed to their
  block's name, as Vulkan's reflection names them, and vertex inputs take the `ATTRIB<n>` semantics Diligent's
  input layouts use (`ComputeHlslAttribSemantic`). FXC's lowest level skips optimization, so HLSL is always
  compiled optimized and the SPIR-V optimizer never runs. A level's shaders compile on all cores, and each
  one's bytecode is kept on disk under the cache path's API and build folder (`shaderbytecode_compute`), so a
  second launch of the same build compiles nothing; other builds' folders are removed after 14 unused days.
  A launch's GLDEFS shaders are made by workers below the frames' priority (`StartHlslJobs`,
  `shaderjob_compute`), the level's own first. A compile that needs one now makes it on the spot, or
  waits for the worker making it.
- **Textures.** Direct3D 12 places each texture without render-target or depth binding in shared 64 MB heaps
  rather than making it a committed resource (`ComputeD3D12TextureHeapSize`, DiligentCore patch 0004), as a
  committed resource each took a level's textures seconds to make; the dev-mode `fua_dg_d3d12_placed 0`,
  read when the device is made, commits each again.
- **Rows.** Diligent's Direct3D devices take rects and NDC as its Vulkan device does, so nothing is flipped.
- **Storage buffers** are ByteAddressBuffers, made raw (`rawStorageBuffers`).
- **Vertex and instance ids.** `SV_VertexID` and `SV_InstanceID` count from 0 in every draw, not from its
  first vertex or instance. The decals read their record from an instance-rate attribute, and the dynamic
  stream's draws pass their first vertex as their first instance, read back from a buffer of 0, 1, 2…
  (`vertexIdFromZero`, `ComputeDrawFirstInstance`, `FUA_VERTEX_ID_FROM_ZERO` in `kDynamicVS`).
- **Gating.** Direct3D 11 binds each material, as OpenGL does, and like OpenGL reads a binding only at its
  commit, so a level buffer's growth rebinds the materials in place (`bindingsReadAtCommit`); 12 keeps the
  material array when its binding tier allows. Neither has ray queries through FXC, so mirrors use the raster
  path.
- **Swapchain.** A DXGI swapchain takes a new window size only when told (`swapChainSizedOnce`).
- **Textures.** Direct3D 12 waits on each texture's own allocation, so a level's precache makes its textures
  on all cores in batches (`makesTexturesInParallel`, `CreateDeviceTextures`); `load/precache_pixels`,
  `load/precache_create` and `load/precache_send` say where a level start's texture time goes.

Vulkan's vsync off asks for the immediate present mode before mailbox
(`deps/patches/DiligentCore/0002-vulkan-vsync-off-prefers-immediate.patch`), as NVIDIA held mailbox to the
refresh in a fullscreen window while Direct3D and OpenGL ran uncapped.

## The frame

The backend's frame is drawn into an offscreen target at the screen's size (`diligent/dgtarget.cpp`) and drawn up to the
window, linearly filtered, at present, as GL's scale buffer is, so `vid_scalefactor` and the scale modes render
at the virtual size; screenshots and the replay read that target. It keeps the last frame for the screen wipes
(`diligent/dgwipe.cpp`): the old screen copied at `WipeStartScreen`, this frame drawn and copied at
`WipeEndScreen` with its 2D dropped, and each tic's melt, crossfade or burn (`features/wipe`) drawn under the
console and menus. The save picture is the player's last view drawn at the picture's size through the camera
texture path (`RenderSavePicture`), with the screen's tint applied on the CPU (`ComputeApplyScreenFill`). A level
settles before its first view (`SettleLevelScene`), since the map bakes it whole, so that view and a wipe's new
screen are drawn rather than black. Each wipe step is a frame of its own and starts its 2D afresh (`D_WipeStep`);
the console and menu piled up under one generation before, and a browser refused the frames drawn past the 2D's
vertices (`ComputeRebuild2DVertices` now builds them for every quad recorded).

On WebGPU the backend frees its own GPU memory: each texture and buffer it makes (`CreateDeviceTexture`,
`CreateDeviceBuffer`) and the swapchain's own two are kept by handle (`DeviceApi::keep`,
`computation/keptobjects_compute`) and destroyed after the first present once nothing holds them
(`FreeReleasedObjects`). A browser frees a released one only when its garbage collector runs, and a page resized a
few times ran out of GPU memory first. Vulkan frees them itself. Textures' handles and buffers' are kept apart: a
browser numbers each kind from one, and a buffer sharing a kept texture's number went unkept and waited on the
collector (queue #48). Diligent's WebGPU device keeps every upload page it ever made, so the scene buffer is kept
while the level fits it and its big writes go in upload-page-sized pieces (`kUploadPageBytes`, `dgupload.cpp`).
Every page one frame needs stays in that pool, and a level goes up in one frame, as does a rebuild of it, so
`SceneUpload` and `RefreshMovedGeometry` flush the context each time `kUploadFlushBytes` have gone while they run
(`UploadFlushing`, `ComputeUploadFlushDue`): Sunder MAP11 kept 48 MB of pages a load and 96 MB after a save was
loaded and flown around, and Firefox ran out of GPU memory.
A material and translation are found in the texture cache and the slot table by `computation/materialindex_compute`,
where a walk over thousands of Complex Doom sprite frames, for every slot of every binding refill, took 11% of a
fight's frame. The slot table and the bindings per material file a game translation under its palette
(`ComputeSlotTranslation`), since ACS, a player's colour change or a reused corpse slot redefines a translation
under the same number (scenario `translationchange`); every material array is filled through `MaterialSlotSRV`,
which hands a brightmap's slot its brightmap (`ComputeSlotKind`).
The array holds up to 8192 slots (`kMaxMaterialSlots`; `dgdevice_vk.cpp` sizes the descriptor pools for four of its
bindings), and a full table gives a new key the slot least recently reserved that neither of the last two dynamic
reservations used and no baked record pins (`computation/slotrecycle_compute`). A reservation finds every sprite's
keys before it makes any (`ComputeReserveSlots`), once per sprite list, and `BuildDynamic` draws with the slots it
kept (`DynamicPieceSlots`). A world binding's resources are checked once after each fill, not on every
draw loop's commit, and a buffer, texture or camera target written since is made ready to read before the next one
(`computation/resourcestate_compute`), which only a device with a material array tracks, since only a world commit lets go of what was written. A frame's slots are all settled
before its fill and the table is sealed from the fill to the frame's end, so a recycled slot never changes under a
binding a frame draws with. A slot outside the array reads slot 0 in the shaders (`ComputeHeldSlot`, `fuaHeldSlot`),
as a read past the descriptors can hang a card. A fill on a retired binding writes only the slots changed since that binding was filled,
and with the array live a translucent or animated batch draws with the world binding rather than a binding of its own,
each of which held the whole array (scenario `slotrecycle`).
A plain additive sprite draws on the translucent sprites' pipeline, whose shader leaves its colour multiplied by its
alpha and an additive piece's alpha 0 (`kWpBlendPremul`, `ComputePremulPipeline`), so each keeps its own blend while
the sorted pass binds one pipeline where it switched between two; a colour lands within one level of the two
pipelines' (scenario `premulblend`), a GLDEFS-shaded sprite keeps its own pipeline, and `fua_dg_premulblend`
("Batch translucency" in Video Mode) turns it off.
The working set dynamic pieces asked for in the last frame and the last 1, 2 and 5 s, with their peaks, goes to
`gpu/slots/` (`computation/slotreport_compute`).
`features/telemetry` reads what the page holds by label (`gpu/page/`) beside the backend's own (`gpu/mem/tag/`).
Every start, a `wad_reload` restart's included, calls `ForgetBackendTextures` (from `features/frame/framedriver.cpp`), so the caches keyed on the old textures and materials go before new ones can reuse their addresses.

A piece that changes texture leaves its shared batch for one of its own on the end, and each later change is
written over that one where it lies (`RefillOwnSlot`, `ComputeHoldsOneSlot`), so a surface a script keeps swapping
never adds up to a whole-level rebuild (scenario `textureswaps`).

At exit the backend shuts down before the static destructors (`ShutdownBackend`, an `atterm` in
`diligent/dgwindow.cpp`): the swapchain goes while its window is still there, the frame fence while the console
its destructor reports to is still there, and Diligent's messages stop reaching the console. A quit crashed when
the fence's message reached a console that had already been freed (scenario `quitclean`).

Every 2D draw is recorded through `features/draw2d`'s `Record2DCanvas` into its frame's capture, which the
backend's frame buffer draws.

A decal glued to a wall is drawn with GL's polygon offset, `-1` times the slope and `-128` resolvable steps
(`RasterizerDesc.SlopeScaledDepthBias` and `DepthBias`). The two were swapped before, so a decal seen square
on had no slope term to lift it and fought its wall (scenario `walldecal`). The sky's fade layer is drawn over
the dome in the fog `features/visibility` derives, and not over a sky box, as GL's `RenderBox` draws none
(scenario `skyfog`; its pipeline was refused every frame before, for want of its shaders).

A frame signals a fence as it is presented, and one more than `fua_dg_frames_ahead` (2) ahead of the GPU waits
for it (`computation/framepacing_compute`). `vid_vsync` picks the present interval, FIFO when on and mailbox
when off, and the swapchain's image count (`ComputeSwapchainImages`): three for mailbox, since with two it had
none free to draw into until the next vblank and Sunder MAP10 ran at the monitor's refresh interval instead of
1.0 ms; two for FIFO, since with three the CPU queued a second frame and at 144 Hz could settle into
1.1/5.7/13.9 ms frames that each showed for one refresh, a judder on screen. Diligent keeps a swapchain's count
for its life, so a `vid_vsync` toggle remakes it at the next frame's start (`FollowBackendSurface`).
`fua_debug_swapchain_images N` forces the count, and scenario `vsyncpacing` (a real display, locally) fails
with it at 3: twenty one-frame stalls, each followed by a recorded second held to even frame times. The
benchmark's unpresented frames are submitted and finished as Present does both; it finished none, so on wdiex02
Diligent's dynamic heap ran out inside `fua_diligent_bench` and the engine died.

The translucent pass sorts by `ComputeTranslucentSortKey`, the order `ComputeDrawsBefore` states packed into
one 128-bit number per draw (tested to agree with the rule on every pair of 576 draws), so the sort compares
integers rather than walking the rule.

Distance alone cannot place a draw against a long or tall translucent wall, whose centre may be farther than what
stands behind it: a corpse behind the foot of a waterfall was painted over the water. With a translucent wall in the
pass, `ComputeWallOrder` then puts what a wall covers before it and what covers the wall after it, by the side of its
line as `HWDrawList::SortWallIntoWall` and `SortSpriteIntoWall` do. Of two walls crossing like an X one goes by its
centre, where UZDoom would split it. Scenario `wallorder`.

A sprite standing across such a wall is cut where the wall meets it, the part beyond drawn before the wall and the near
part after. `ComputeSpritePiece` makes each piece a copy of the sprite's own 36 words with its edges and texture
coordinates moved, written behind the frame's words for that pass, so it batches as the sprite would. Any upright sprite
is cut, camera-facing ones too, which UZDoom leaves whole; one that leans (an XY billboard, a rolled or flat sprite) goes
by its centre in both. `fua_dg_blendcuts 0` cuts none, to measure against. Scenario `spritecuts`.

A sprite or wall standing across the height of a see-through floor or ceiling is cut there too, as UZDoom's
`SortSpriteIntoPlane` and `SortWallIntoPlane` do, or a tree behind a glass statue was drawn whole over its tops.
`ComputeBlendLayers` orders the pass by the planes' heights, far side first, and hands out the pieces. A sprite's piece
is made as above; a wall's triangles are clipped to the heights (`ComputeHeightSlab`, where they were baked, so the
shader lifts them as it does the wall) into a small buffer of the pass's own.

A height splits the pass only where it must (`ComputeHeightSplits`): something stands over or across the plane's ground,
or distance would draw the pair the wrong way round. Every top of a statue lies wholly before or behind each of its
walls, so near and far already have it right; cutting its 70 walls at all its heights turned 137 draws into 955 for
nothing. The counter `scene/plane_pieces` is the pieces planes made. Scenario `planecuts`.

Distance has nearly every such pair right (all but 2 in a hall of a hundred pools and six hundred sprites), so only a
draw on the wrong side of a wall moves, with what must stay before it. Regrouping the whole list by its walls instead
gave the same picture with 2.3 times the pipeline switches, as neighbours no longer batched. Scenario `wallorderload`
holds the switches near the distance sort's in halls crowded with pools, panes, grates and sprites.

Only the faces towards the eye reach that sort. The walk marks a wall by the side it is seen from, so inside water its
outward faces are never listed, nor its inward ones from outside; a flat is marked by its subsector, so the pass leaves
out a surface seen from behind itself (`ComputeFacesAway`). `fua_dg_blendsides 0` turns both off, to measure against.
A walk also takes no account of height, so a piece over or under the screen is left out by its box first (`PassReach`,
`fua_dg_passcull 0` keeps them).

Sprites in that pass write no depth, so a flat translucent model surface (a ground disc, a ring) sorted by its
centre painted over the feet of every monster standing on it beyond that centre. The translucent pass
orders a model FUAMODEL names a `FlatSurface` (features/models) as a floor or ceiling over its own
footprint: `ComputeFlatPlaneOrder` moves it behind the draws on the eye's side of it and what lies wholly beyond it
behind it, and `BuildDynamic` first cuts a sprite quad that crosses one at its height (`ComputeSplitQuadAtHeight`),
so a ring at a monster's waist is under its legs and over its body. It is opt-in because detecting every flat model
cost a Complex Doom fight 0.85 ms a frame on average (its 1,750 blood pools and decals); a mod naming none pays a
flag test per model piece. A flagged surface may be up to 12 units thick, a sprite reaching up to 12 units past one
counts as on the side holding the rest of it (`ComputeFlatSide`), planes never move each other, and a `FlatGrid`
finds the overlaps. A rolled quad whose sides do not both cross the height stays whole. Our GL renderer keeps its
centre order; UZDoom's GL is the reference (scenario `flatmodelfeet`).

`vid_fps` shows the backend's frame time (`rendererrate.cpp`): the frame is split where the backend starts
drawing (`EngineFrameDone`), the engine's part before it (`frame/engine_ms`) and the backend's after
(`frame/backend_ms`). Its fps is the frames drawn in the last whole second, which a limit or a
browser's refresh holds, never what the frame time would allow.

The sky is three files: the level's dome or box and the fade (`diligent/dgsky.cpp`), the skybox portal and
the surfaces painted from it by screen position (`dgskyportal.cpp`), and other skies' pictures
(`dgskylooks.cpp`), sharing `dgsky_internal.h`. A level's set-up makes every sky its sectors can show
(`PrepareSkyLooks`, `ComputeLevelSkyKeys`) with the player's view's pictures of them (`ComputeSkyLookPicturesAhead`),
so a transfer line's sky first seen in play costs no pipeline, texture or target. The dome's lower half shows the
texture over again, so it repeats both ways where a box's faces clamp, as UZDoom binds them, and a traced mirror's
sky does too (scenarios `skybelow`, `rtskybelow`). Line mirrors are `dgviews.cpp`; reflective planes and
stacked views, drawn into pooled targets, are `dgviewtargets.cpp`.

Every pass `DrawWorld` draws binds its own targets through `BeginPassTargets` (`dgscene.cpp`): its colour,
depth and normals, and its size, which the scene constants and the light grid take. A mirror, a reflective plane,
a stacked view, the skybox and a camera texture each have a G-buffer of their own, so the decal pass marks what
that view drew; it read the player's view's depth and normals before, and drew no floor mark in any other view.

A pass with a walk of its own draws only the level's pieces that walk reached (`DrawWorldRun`,
`computation/piecereach_compute`): the pieces are filed by the subsector or sidedef that shows them, the walk's
marked ids name them, and their vertices go out as a few runs, gaps of up to `kReachBridge` vertices drawn through
since the vertex shader drops what the walk missed anyway. The translucent batches are found the same way, and the
walk bits are sent as the 4 KB blocks that changed (`ComputeTakeChangedBlocks`). On Ar Luminae MAP01, whose sky and
stacked sectors each sent 2 million vertices a view, the GPU went from 6.6 to 1.9 ms a frame. A view with no walk
(a mirror's) still draws the whole level. `fua_dg_reachdraws 0` draws everything, for comparison
(scenario `reachdraws`, counters `draw/world_runs` and `draw/world_verts`).

A frame's sprites, models and decals are laid out on the main thread (`computation/dynlayout_compute`, each
slot found there, since finding one may make it) and their records and vertices written on the job pool in
chunks of 64. On Sunder MAP10 with the monsters awake that took `BuildDynamic` from 0.13 to 0.09 ms.

`BuildLightClusters` bins the frame's dynamic lights into the cluster grid a band of cells at a time, each depth
slice's rows in `kClusterRowGroups` bands on the job lanes, every band walking the lights in order and writing only its
own cells, so each cell lists its lights as one pass would (`computation/lightbin_compute`).
Lights reaching no more than 16,384 cells in all are binned on the main thread instead, touching only those cells
(`SparseLightBins`): a grid of 1920x1080 has 18,432, and Ar Luminae's 190 lights reach 1,200 of them, so laying out the
rest was most of a view's binning (`draw/clusters` 0.52 to 0.22 ms over three views).
The lights' ranges are projected on the lanes too, and each band zeroes,
caps, lays out and fills its own cells and table pairs from its start in the bands' running sum; only a frame whose
runs would pass the index buffer is cut in one pass, as before. A view that moved since the last bin sends the grid
without comparing it to, or copying it into, the upload shadow (`ComputeUploadDue`), which it forgets so that no later
frame matches it (`draw/clusters`). The frame's two sorts, the dynamic pieces' order and the translucent draws',
are stable radix sorts that skip the key bytes every key shares (`computation/radixsort_compute`).

The sector light table (`fua sector light`, `kSectorLightWords` a sector) holds each sector's light level, floor
and ceiling lights and colormap, read from the render copy and its changed entries sent once a frame
(`UpdateSectorLightTable`, `ComputeTakeChangedBlocks`), the entries read and compared again only for the sectors the fills took since
(`features/gamecopy` `DrainTakenSectors`), and every entry after a level change (`ComputeCopyTableWhole`). A level surface its sector lights carries where its light comes
from in its record (`computation/sectorlitrecord_compute`, `kTexFlagSectorLit`), and the scene and traced-mirror
shaders shade it from the table each frame (`FUA_SECTORLIT_GLSL`, `ComputeSectorLitShade` its CPU twin), the
level's light settings and the player's weapon light in `uShadeEnv`, `uShadeEnv2` and `uShadeFog`. On Sunder
MAP11 99.8% of the level's surfaces are lit from it, and a frame's surface records sent for light changes went
from about 110 to under one; `fua_dg_sectorlit 0` bakes every surface's shading into its record.

The dynamic stream is one 32-bit reference a vertex (`kDynamicVS`, which the world pipelines that are not the
level's use). A plain sprite is packed with its four corners into 112 bytes (`computation/spritepack_compute`)
and its six references name its corners; anything the packed form cannot carry bit for bit (a warp, a glow, a
tint, a colour off an 8-bit step, a sprite a traced mirror reads) keeps its whole record behind the level's and
its vertices among the stream's words. A Complex Doom fight's 6,500 sprites a frame went from about 384 bytes
each to 136, and its uploads from 3.5 to 1.8 MB a frame in Firefox. The words buffer (`fua dynamic data`) is bound on each binding, so it grows with the piece buffer in
`EnsureDynamicRecords` (`ComputeDynWordsBound`) and the bindings are made again with it (`LevelBuffersReplaced`).

A model surface is blended and placed by the vertex shader, as GL's `main.vp` does, rather than on the CPU
(`features/levelmesh/computation/modelgpu_compute`). Each model's keyframes and indices are sent once, the first frame
a surface of it is drawn, into a buffer bound on each binding beside the words (`fua model geometry`, `diligent/dgmodelgeo.cpp`),
which grows as `fua dynamic data` does, up to what one storage buffer binds, and is dropped when the models are
(`ModelsGeneration`); a model past it draws from the CPU. A surface takes an 8-word record after the model matrices (its
run's first vertex, its piece, both keyframes, the blend, its indices, its matrix) and every one of its corners the
same reference to it, `0x40000000` and the record's word, so the shader finds the corner from `gl_VertexIndex`, which
counts from the run's `StartVertexLocation`. `ComputeModelCorner` is the shader's model branch word for word, tested
against the CPU's corners. The translucent pass's height and footprint come from each keyframe span's box, kept
between frames, under the matrix. Surfaces whose corners are read on the CPU stay there: FUAMODEL's `FlatSurface` models, and every one on a device that has not set `SetGpuModelStorage` (WebGPU).
`fua_mesh_gpumodels 0` puts them all back on the CPU; `gpu/model_surfaces` counts the GPU's. Scenario `gpumodels`.

The deferred decal pass draws each floor or ceiling mark over a screen rectangle the CPU works out
(`computation/decalbounds_compute`): the cube round everything the mark can paint, its run-out radius, its centre riding
its plane, cut at the near plane, so a mark behind the eye is not drawn and one beside it covers only the part in front.
In a DnD fight the vertex stage's own rule had drawn three in four marks over the whole screen. The mark's record
carries the centre already riding its plane, so no table of every sector's planes is built or sent each frame.

Nothing the GPU needs is made by the frame that first draws it. The deferred decal pass's pipelines are built
with the scene's (`EnsureDecalPipelines` in `BuildSceneBuffer`), and once the level is uploaded the backend makes
every texture the engine marked for precache (`FBackendRenderer::PrecacheTexture`, `features/fua-caching`): the
level's walls, flats and skies, its actors' sprites, animation and switch frames and the decal graphics, as
`computation/precache_compute` orders and budgets them. `fua_dg_made` lists what was made while the level was
played instead, and `fuactl scenarios madeinplay` fails on any shader or pipeline among them.

A face or weapon sprite without mips uploads only the texels its trimmed quad shows, not its whole framed canvas
(`FMaterial::ValidateSprite`, `computation/materiallayout_compute`'s `ComputeSpriteCrop`): a mod's TEXTURES sprites
often leave most of a large canvas empty. The cut is taken from the finished framed picture, so every texel drawn is
the one the framed texture holds. `fua_dg_sprite_crop 0` is the A/B, `fua_dg_sprite_crops` reports what cropping
saves, and `fuactl scenarios spritecrop` fails on any pixel the crop changes.

The precache runs on the main thread, so it keeps the window answering Windows. About every 100 ms it peeks at the
thread's input and leaves it queued (`Fua_KeepWindowResponsive`, `dgplatform.h`), so a slow first load is never
marked Not Responding. Peeking only posted messages did not count. On Linux it pumps SDL's events, which answers the
window manager's pings. macOS still needs one; `dgcocoa.mm` notes what to try. `fua_dg_verbose 1` prints the longest stretch
between peeks. `fua_dg_precache_responsive 0` is the A/B. `fua_debug_precache_stall_ms` slows each material to make
a slow machine's load, and `fuactl scenarios precacheresponsive` fails if Windows' hung flag goes up with the peeks
on (or stays down with them off). The sprites of each decoded window have their trims found on the pool first
(`TrimSpritesAhead`, `features/materials`), so making their materials builds no picture on the main thread.

The device takes a reference at creation that is never let go (`dgprobe.cpp`), so exit does not destroy it: its destruction finalizes glslang, whose global mutex is gone by then on macOS, and the many static objects holding the device rule out releasing it sooner.

`computation/levelsetup_compute` steps a level's set-up (bake from the map, upload, retry, give up, which stops the game where nothing else can draw the level);
`PresentFrame` and `SceneDrawable` are shared by the world's frames and the 2D-only
ones. A build without the backend (`FUA_DILIGENT` off, a dedicated server) takes its entry points from
`backendstubs.cpp`, each answering that there is none.

## Engine hooks

| file | hook | what for |
|---|---|---|
| `d_main.cpp` | `FrameTimingBegin` | start the frame clock `vid_fps` splits |
| `v_video.cpp` | `BackendRateLive`, `BackendRateShown`, `ComputeRateText`, `ComputeRateBox` | `vid_fps` shows the backend's frame time, `fua_fps_scale` times larger |
| `win32/hardware.cpp`, `posix/sdl/hardware.cpp`, `posix/cocoa/i_video.mm` `I_CreateRenderer` | `CreateLaunchRenderer` | the backend's renderer, on every client build |
| `win32/win32video_backend.cpp` | `CreateBackendFrameBuffer` | the backend's frame buffer over the engine's window |
| `win32/i_main.cpp` `WinMain` | `RunAsGLHelper` | a launch with `-fua_glwarm` links an OpenGL batch and exits before the engine starts |
| `posix/sdl/sdlvideo.cpp` | `CreateBackendFrameBuffer`, `ForgetBackendWindow`, `BackendKeepsWindow`, `I_EngineWindow` | the backend's frame buffer, its swapchain dropped before a mode change destroys the window, and on OpenGL the window kept, since it carries the GLX context Diligent swaps on |
| `features/hwrender/backendvideo.cpp` | `BackendWindowNeedsGL` | the engine's window made for GL on Linux, where the backend's OpenGL device attaches to a context the engine makes |
| `posix/sdl/i_input.cpp` | `I_EngineWindow` | the window mouse warps and grabs |
| `posix/cocoa/i_video.mm` | `CreateBackendFrameBuffer`, `I_EngineContentView` | a CAMetalLayer content view and the backend's frame buffer |
| `features/frame/playerview.cpp` | `NoteWorldView`, `StandaloneActive` | the frame drew the world |
| `features/frame/backendrenderer.cpp` | `BeginBackendOnly`, `SettleLevelScene`, `RenderSavePicture`, `RenderBackendCamera` | a level settled before its first view; the save picture; camera textures |
| `features/hwrender/backendvideo.cpp` | `WipeStart`, `WipeEnd`, `WipeTic`, `WipeCleanup`, `PreparePoly` | the screen wipes and the textured automap |
| `g_game.cpp` `G_DoSaveGame`, `r_renderer.h` `FRenderer::SaveWritten`, `features/frame/framedriver.cpp` | `RenderSavePictureLater` | in a browser the save is written with the placeholder picture, and the picture goes into it once it is read back |
| `features/materials/textureinfo.cpp`, `material.cpp`, `hqresize.cpp`, `features/levelprep/levelprep.cpp` | `FMaterial::TextureBuffer`, `FMaterial::FlushAll` | texture reads and flushes |

## Pipeline and binding lifetimes

A pipeline holds nothing of a level, so it outlives every level, hub returns included, and is made again only when a
setting that shapes it changes (the filter, `fua_dg_cull`, `fua_dg_premulblend`, `fua_dg_spirv_optimize`, the scene's
format, the slot count) or at shutdown (`ReleaseScenePipelines`). The level-sized buffers (`Pieces`, `StackVis`,
`DynData`, `ModelGeo`, `SectorLight`, `computation/levelbindings_compute`) are on each binding (`BindLevelBuffers`),
so a level change, or a buffer outgrown mid-level, releases the bindings (`ReleaseLevelViews`, `LevelBuffersReplaced`)
and the next ones take the current buffers. A GLDEFS shader's pipeline carries the read of its source it was made from,
and is made again once that source is read again (`ComputeUserPipeline`). The traced mirror's pipeline alone holds the
level's materials for its rays and is made again each level. `fua_dg_check_level_bindings` (dev mode) counts a committed
binding holding a stale buffer in `gpu/stale_level_bindings`, and `scenarios hubreturn` requires none, and no pipeline
made on a return.
