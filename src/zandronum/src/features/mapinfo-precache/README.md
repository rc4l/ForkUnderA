# mapinfo-precache

Ports the `PrecacheClasses` and `PrecacheTextures` MAPINFO map keywords from
UZDoom. (The base engine already had `PrecacheSounds`.)

- **Keywords:** `PrecacheClasses = "<class>"[, ...]`, `PrecacheTextures = "<tex>"[, ...]`
- **Class:** PORTABLE (real behavior)
- **Upstream:** PrecacheClasses uzdoom@65e158954, PrecacheTextures uzdoom@3849cb862

## Behavior

Both feed the level's precache so the named assets are cached at level load rather than hitching
on first use:

- `PrecacheTextures`: each named texture is marked in the hitlist. MAPINFO is read before the texture
  manager starts, so the names are kept and resolved at precache time.
- `PrecacheClasses`: every state sprite of each named class is added to the sprite list, so its
  graphics precache with no instance spawned, and `features/fua-caching` adds the classes to the
  level's cached-class set.

## Code hooks (in-place)

- `src/zandronum/src/g_level.h`: `level_info_t::PrecacheClasses` and `PrecacheTextures`, both
  `TArray<FName>`.
- `src/zandronum/src/g_mapinfo.cpp`: `level_info_t::Reset()` clears both, and the
  `DEFINE_MAP_OPTION(PrecacheClasses/PrecacheTextures)` handlers fill them.
- `src/zandronum/src/v_video.cpp`: `DFrameBuffer::GetHitlist()` adds each class's sprites.
- `src/zandronum/src/textures/texturemanager.cpp`: `FTextureManager::PrecacheLevel()` resolves and
  marks the textures.
- `src/zandronum/src/features/fua-caching/fua_caching.cpp`: the cached-class set takes the classes.
