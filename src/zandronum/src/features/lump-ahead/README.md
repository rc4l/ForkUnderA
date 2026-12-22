# lump-ahead

A launch and a level start each read thousands of lumps one at a time on the main thread, since an archive has one
reader. With DnD and Lexicon that was 0.56 s of texture probes at launch (72,252 textures) and 0.33 s of the pictures
a level's precache decodes ahead. `zx::lumpahead::ReadLumpsAhead` reads many lumps at once on the job pool instead:
each pool lane opens its own handle on each archive it reads from, and inflates its lumps there. What gets made from
the bytes is still made on the main thread, in the same order.

A lump the pool cannot read (one in an archive inside another, one read from memory, a method other than stored or
deflate, an encrypted one, an empty one, or one whose read fails) comes back unread, and its caller reads it as before,
so a corrupt lump is reported as it was.

- **Computation:** `computation/lumpahead_compute` (`ComputeAheadReadable`, `ComputeAheadLength`,
  `ComputeZipDataStart`), tested in `lumpahead_compute_test.cpp`.

## Hooks

- `files.h`: `FileReader::StartOffset`, to tell a whole file from a part of one.
- `resourcefiles/resourcefile.h` / `resourcefile.cpp`: `FResourceLump::ReadThrough` (false by default) and
  `FResourceFile::OpenSeparateReader`.
- `resourcefiles/file_zip.cpp`: `FZipLump::ReadThrough`, which reads the local header through the lane's handle and
  leaves the lump unchanged.
- `w_wad.h` / `w_wad.cpp`: `FWadCollection::GetResourceLump` and `OpenLumpStart` (features/lump-prefix's reader over
  bytes already read).
- `textures/texture.cpp` / `textures.h`: `FTexture::CreateTexture` from a start already read; `ReadAheadLump` and
  `ReadAhead(source)`.
- `textures/texturemanager.cpp`: `AddGroup` lists its lumps, reads their starts in batches of 4096, then makes them in
  order.
- `textures/pngtexture.cpp`: `FPNGTexture::ReadAheadLump` and `ReadAhead(source)`.
- `features/materials/materials.cpp`: `DecodeTexturesAhead` reads its pictures' lumps here before decoding them.
