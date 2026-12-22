# fua-caching — level-load asset precache (`cl_fua_caching`)

Stock behavior loads every texture and most sounds lazily on first use, and the hitlist only covers each placed
actor's *current* sprite. In effect-heavy mods a mass death streams hundreds of never-seen explosion
sprites and sounds mid-fight, producing multi-hundred-ms hitch frames (measured: Scythe2
MAP30 + Complex Doom `kill monsters`, worst frame 482 ms cold vs 211 ms warm).

`cl_fua_caching` (Int, default 2, archived; menu: FUA Options → Asset caching):

- **0 — Off**: stock lazy loading, byte-identical code paths.
- **1 — Placed actors**: every state of every placed actor class (and its ancestors), and TERRAIN's splash classes.
- **2 — Full (spawn closure)**: mode 1 plus the transitive closure over constant
  DECORATE state parameters (`A_SpawnItemEx("Foo")` etc. are constant-folded to
  `FxConstant` at parse time — read without running the evaluator), drop-item chains,
  actor replacements, and blood types. Run-time-computed spawn classes stay lazy.
  Closure walked breadth-first and capped at 4096 classes (excess reported, stays lazy).
  The dev-mode `fua_caching_acs_names 2` also takes in, after the players' inventory, each class the level's ACS
  strings name (`GiveInventory`, `SpawnSpot`), weighed as held, with its own closure. It is off by default: on DnD it
  cost 1.4 s of load and 800 MB of RAM for no smoother play, since its scripts name its whole shop.

Both modes also mark every frame of a marked texture's ANIMDEFS animation and a marked switch's other pictures
(`computation/animmarks_compute`), and send every DECALDEF template's graphic to the listener the Vulkan backend installs (`FUA_SetDecalPrecache`), which makes the
list when it sets the level up (`features/hwrender/computation/precache_compute`) in tiers: world textures, the placed
actors' sprites, decals, sprites the closure reaches (marked `kHitReach`, `computation/spritetier_compute`), then sprites
reached only from what the players carry (`kHitHeld`; their inventory is walked after everything else, so a mod's
arsenal comes after its monsters). `cl_fua_caching_budget` (Display Options, "Texture precache budget") caps it in MB:
0, the default, is a quarter of the graphics card's memory and at least 512 MB on a desktop, 256 MB on a browser's
device; -1 makes everything. What the budget leaves out loads as it is first drawn.

Sound side mirrors it: property sounds via `MarkPrecacheSounds()` on each closure
class's Defaults, plus constant sound arguments from state parameters, plus (mode 2) every sound the level's ACS
strings name, which scripts play by name (`computation/acsnames_compute` skips message texts; the dev-mode
`fua_caching_acs_names 0` leaves them out, and the `acsprecache` scenario checks both levels). Sounds named by a
computed string (`StrParam`) or inside a native action function stay lazy.

Client-only by construction: callers (`FTextureManager::PrecacheLevel`,
`S_PrecacheLevel`) already skip dedicated servers and demo playback, and nothing here
touches sim state. A summary line (`FUA caching: N textures (X MB) marked in T ms`)
prints whenever the mode is active; `fua_dg_verbose 1` prints the budget and what the backend made and skipped by tier.

## In-place engine edits

- `thingdef/thingdef.h`, `thingdef/thingdef_expression.cpp` — `FStateExpressions::GetOwner()`
  accessor (the flat StateParams table stores the owning class; the closure groups
  constant refs by it).
- `v_video.cpp` (`DFrameBuffer::GetHitlist`) — calls `FUA_MarkCachedSprites()`; sprite
  hitlist entries stamped `8` (`HIT_Sprite`) in modes 1–2 so the precacher builds
  the *expanded* material sprites actually render with (stock `5` built the wall variant),
  plus `16` (`kHitReach`) for a sprite only the spawn closure reaches.
- `textures/textures.h`, `textures/multipatchtexture.cpp` — `FTexture::AheadPictures()`, and a composite's
  `DecodedAhead()`, so its PNG parts are decoded ahead once each and its copy runs on the pool.
- `textures/texturemanager.cpp` (`PrecacheLevel`) — summary Printf; `FUA_PrecacheDecals()` after the renderer loop.
- `v_video.cpp` (`DFrameBuffer::GetHitlist`) — `FUA_MarkAnimatedTextures()` after the sky marks.
- `decallib.h`, `decallib.cpp` — `FDecalBase::AsTemplate()` and `FDecalLib::ForEachTemplate()`, so the templates
  can be walked without a group's `GetDecal` drawing from its random stream.
- `features/frame/backendrenderer.cpp` (`PrecacheTexture`) — hands each marked texture to the backend's queue.
- `s_sound.cpp` (`S_PrecacheLevel`) — calls `FUA_MarkCachedSounds()` before the
  cache/unload loops (the unload loop actively evicts unmarked sounds, so marking must
  come first); sound-count Printf.
- `wadsrc/static/menudef.txt` — `FuaCachingModes` OptionValue + FUA Options row.
- `CMakeLists.txt` — `fua_caching.cpp` registered before `zzautozend.cpp`.
- None for the ACS strings: `FBehavior::StaticGetModule` and `LookupString` are read as they are.
