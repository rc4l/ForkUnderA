# features/materials

Textures for every renderer: a texture's pixels, its layout as a material, and what it is (size, mask,
warp, palette), which the backend reads from here.

## What lives here

- `material.h/.cpp`: `FMaterial` and `FTexturePixels`, moved out of `gl/textures/gl_material.*` the way
  later GZDoom split them. `FTexturePixels` is the CPU half of GL's old `FGLTexture`: Doom's texture
  composition (multipatch, translations), hires replacements and upsampling. `FMaterial` is the
  layers, the shader index, the size and offsets, and a sprite's frame and trim. A renderer hangs its
  own copy of the pixels off `FTexturePixels::mHwTexture` (`hardwaretexture.h`, `IHardwareTexture`),
  which a flush deletes.
- `computation/materiallayout_compute`: the material's layout (`ComputeMaterialLayout`), a sprite's
  trim (`ComputeTrimBorders`), the device's texture size limit (`ComputeStoredDimension`), how a material
  draws (`ComputeMaterialDraw`: a warp, a camera texture, a hardware shader or plain) and whether a
  sprite's may take the one-texel frame (`ComputeMaterialExpands`).
- `computation/texturepixels_compute`: what a texture's pixels say about it: its average colour
  (`ComputeAverageColor`, glows and sky caps), partial transparency (`ComputeTransparency`), its edges
  smoothed (`ComputeSmoothEdges`), its bands of opaque rows (`ComputeTextureBands`) and the COLORMAP's
  fullbright entries a default brightmap shows (`ComputeFullbrightEntries`), and a partial translation's
  texels (`ComputeUsesPartialTranslation`, `ComputePartialTranslation`), or with `fua_translationpalette` each
  texel's entry in the mod's palette (`ComputeReferencePalette`, `ComputeReferenceEntry`), the entries a translation changes
  (`ComputeChangedEntries`) and the texels (`ComputeReferenceTranslation`).
- `computation/hirestex_compute`: the folder an external hires name pattern searches (`ComputeHiresFolder`).
- `computation/texcoord_compute`: `FTexCoordInfo` and how a wall's texture coordinates scale on a
  material (`ComputeTexCoordInfo`).
- `spriteframe.h/.cpp`: a sprite frame's texture for a rotation and whether it is drawn mirrored
  (`gl_GetSpriteFrame`), moved from `features/sprites` so GL's sprites, the backend's and the light list read it
  below the sprites.
- `textureinfo.h/.cpp`: a texture's renderer data (`FTexture::gl_info`) over those helpers: brightmaps, glow
  and sky colours, holes, transparency and edge smoothing, the GLDEFS `brightmap` and `detail` blocks,
  `gl_flush`, `textureinfo` and `r_texture_usehires`.
- `texturebitmap`, `translationpalette`, `skyboxtexture`, `hqresize`, `hirestex`, `hqnx`, `hqnx_asm`:
  moved from `gl/textures` and `gl/` unchanged but for their names (`FTextureBitmap` was
  `FGLBitmap`, `FTranslationPalette` was `GLTranslationPalette`).
- `materials.h/.cpp`: what the backend asks of a material, through an opaque `MaterialRef` (an
  `FMaterial` address, stable for the level and compared by identity): its identity, the frame an
  animated one shows, its brightmap, its pixels under a translation, its sizes (`MaterialRenderSize`,
  `MaterialStoredSize`), whether it has see-through texels (`MaterialTransparent`), and how a wall's
  texture coordinates scale on it (`MaterialTexCoordInfo`).

The texture system keeps its own limits (`SetTextureLimits`: whether a side may be any size, and the
largest), which the backend sets (`AssumeBackendTextures`). A launch also sets the texture system up through `GenerateGlobalBrightmap`
and `CreateTranslationPalette`, and the backend's sky reads a GLDEFS sky box's faces from it (`SkyBoxFacesOf`).

`MaterialIfMade` answers without making a material, so a worker thread may ask; the sprite batch hands a
sprite whose material is not made yet back to the main thread. A tic derive's lanes, which run beside the walk
while it may make materials, read neither: the main thread publishes each sprite frame it resolves
(`PublishSpriteFrame`, slots two a texture, `computation/publishedframe_compute`, in a `features/jobs`
`PublishedTable`), the lanes read it
(`PublishedSpriteFrame`), the slots grow only before the lanes start (`ReservePublishedFrames`), and a material's
deletion (`NoteMaterialGone`) or a flush (`NoteTexturesFlushed`) lets its frames go.

A level's precache makes its materials a window at a time (`ForEachWindowDecodedAhead`): a picture `DecodeTexturesAhead`
decoded is kept until its window is dropped, so a sprite's trim and its pixels read one decode, and a window opened
inside another decodes only what the outer one does not hold. `MaterialPixelsMany` makes a window's pixels: a decoded
picture neither complex nor translated, with no hires replacement, is copied on the job pool (`ComputeCopiesBeside`),
at most one copy of a texture at once (`ComputePooledCopies`), and the rest follow on the main thread in their order.
Before them the hires lookups first copies make (`FTexturePixels::LookUpHires`, kept in order by `TakeHires`) are
searched on the pool, each external folder checked once (`PrepareHiresLookup`, `ComputeHiresFolder`), and
`gl_PrepareUpsampling` makes the `r_texture_hqresize` scaler's tables. Before its materials are made, the window's sprites
have their trims found on the pool by the same rule (`TrimSpritesAhead`, `FTexturePixels::MeasureTrim`). A trim is kept on
the sprite's picture, so twin composites and a sprite's framed and cropped materials find it once, and
`FMaterial::TrimBorders` measures on the main thread only what the pool did not. The dev-mode `fua_pooled_pixels 0` makes
every one on the main thread, for timing a level start against.

A face or weapon sprite draws with a cropped material (`MaterialForSprite`, `FMaterial::ValidateSprite`, `gl_info.Material[2]`)
while the backend allows it (`SetSpriteCropping`): it shares the framed material's picture, but its texture holds only what
the trimmed quad shows (`ComputeSpriteCrop`, `ComputeCroppedLayout`), cut from the finished framed buffer
(`ComputeCropInBuffer`, `ComputeCropPixels`), so each texel drawn is the framed one. A sprite's brightmap is laid out as
the sprite is (`FMaterial::BrightmapOf`, which `MaterialBrightmap` gives): framed with a framed sprite, as GZDoom frames
both, and cut to a cropped sprite's own crop (`BrightmapCutTo`, a `Material[2]` whose crop is not its own and that no twin
shares), so one coordinate reads the same texel of both; `ComputeSpriteCropLayers` lets a sprite crop with that one layer,
and `fua_dg_sprite_crops` counts those brightmaps. A sprite with another layer, a shader, a hires picture, a camera or a
warp keeps its framed material; the `brightsprite` scenario judges a striped brightmap against UZDoom on both binding
paths, and `spritecrop` holds a brightmapped sprite. Identical TEXTURES composites share one picture:
`FindCompositeTwins` points each composite identical in size, use and every part to an earlier one
(`computation/compositetwin_compute`) at that one's pixels (`FTexture::GetPixelSource`), whose materials then share a base
layer and the backend one texture; the dev-mode `fua_share_composites 0` at launch gives each its own, and
`fua_composite_twins` counts them.

It also keeps glstuff's square (plain white `glsquare.png`), round and smooth particle pictures and the mirror sheen
(`ParticleTexture`, `MirrorSheenTexture`).

## In-engine hooks

- `textures/textures.h`: `gl_info.SystemTexture` holds `FTexturePixels`, `gl_info.Material[2]` a sprite's cropped material,
  and `FTexture::GetPixelSource` the texture a material's pixels come from; `FTexture::DecodedAhead` (a PNG's in
  `textures/pngtexture.cpp`) says a copy reads no file.
- `win32/win32video_backend.cpp`, `posix/sdl/sdlvideo.cpp`: `FMaterial::FlushAll` on a mode change.
- `textures/texturemanager.cpp` `FTextureManager::Init`: `FindCompositeTwins` once every texture is in;
  `textures/multipatchtexture.cpp` holds it, `FMultiPatchTexture::GetPixelSource` and `fua_composite_twins`.
- `features/sprites/spritebuild.cpp`, `features/sprites/pspritebuild.cpp`: face and weapon sprites take
  `MaterialForSprite`, an actor with a `fua_Material` the framed one.
- `gi.h`, `gi.cpp`, `g_mapinfo.cpp`: GAMEINFO's `fua_partialtranslations` (`gameinfo.fua_partialTranslations`), which
  `FTexturePixels::CreateTexBuffer` and `DecodeTexturesAhead` read: a translated true-colour picture keeps its own
  colours where the translation changes nothing, and its changed texels keep their brightness. Its
  `fua_translationpalette` (`gameinfo.fua_translationPalette`) names a palette lump, which `G_ParseMapInfo` has
  `LoadTranslationReference` read; the texels then match that palette instead of the loaded one.

- `features/hwrender/diligent/dgwindow.cpp`: `SetMaterialGoneHook(ForgetMaterial)` when the swapchain is made, cleared
  at shutdown. `FMaterial::~FMaterial` calls it, so the backend drops the texture, bindless slot, bindings and atlas
  entry it keeps under that address before a new material can take it; a save picture remade on every move over the
  save list otherwise left its picture to the next sprite or HUD icon made there.

`materials.cpp` reads `FMaterial`, `FTexture`, `TexMan` and `FTranslationPalette`.
