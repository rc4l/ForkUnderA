# lump-prefix

At launch the texture manager probes every graphic lump to learn its format and size (`FTexture::CreateTexture`). It
used to cache each lump whole, so each deflated graphic in a pk3 was inflated whole for a header of a few dozen bytes:
0.7 s of a launch with DnD and Lexicon (30175 lumps, 210 MB). The probe now reads through `Wads.OpenLumpPrefix`, which
inflates a deflated lump's first 2 KB alone and caches the lump whole only when a read goes past them. Fewer than 500 of
those 30175 did.

- **Computation:** `computation/lumpprefix_compute` (`ComputePrefixSeek`, `ComputePrefixReadCount`,
  `ComputePrefixNeedsWhole`), tested in `lumpprefix_compute_test.cpp`; they read as `FWadLump` reads a cached lump.

## Hooks

- `resourcefiles/resourcefile.h`: `FResourceLump::ReadPrefix`, -1 by default.
- `resourcefiles/file_zip.cpp`: `FZipLump::ReadPrefix`, for a deflated lump not cached already.
- `w_wad.h` / `w_wad.cpp`: `FWadCollection::OpenLumpPrefix` and `FPrefixLumpReader`; a lump `ReadPrefix` declines opens
  as `FWadLump` did.
- `textures/texture.cpp`: `FTexture::CreateTexture`'s probe.
