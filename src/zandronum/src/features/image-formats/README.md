# image-formats

Picture formats UZDoom loads that the engine did not.

- **16-bit PNG**: grey, grey with alpha, RGB and RGBA at 16 bits a sample. Each sample keeps its high byte, and
  a tRNS key clears the pixels matching it at full depth, as stb_image loads them for UZDoom. `grAb` offsets
  are kept, as UZDoom keeps them.
- **ANM** (Deluxe Paint Animation, `LPF `): the first frame as a 320x200 picture in the file's own palette, as
  UZDoom's `anmtexture.cpp` draws it through animlib. The decoder is our own, bounded where animlib reads and
  writes past its buffers on a damaged file.
- **Startup screen lumps**, by name and exact size, as UZDoom's `startuptexture.cpp`:
  - `STARTUP`: Hexen's 640x480 page, 16 colours in four bit planes, in its own palette.
  - `NOTCH` and `NETNOTCH`: Hexen's progress notches, in `STARTUP`'s palette (black without it).
  - `STARTUP0`: Strife's background, 95 of its rows put where Strife's startup screen shows them.
  - `STRTPA1`-`STRTPD1`, `STRTLZ1`, `STRTLZ2`, `STRTBOT`: Strife's startup pictures, game palette.

## Files

- `computation/startupimage_compute`: the startup lumps' names, sizes and kinds, UZDoom's raw-picture check
  (`ComputeLooksLikeRawPage`, which `textures/rawpagetexture.cpp` uses too), the 6-bit palette, planar and
  notch pixels, and Strife's background.
- `computation/anm_compute`: `ComputeIsAnm` and `ComputeAnmFirstFrame`.
- `computation/pngdecode_compute` (`src/computation`): `ComputePngFormatSupported`, `ComputePngBytesPerPixel`,
  `ComputePngTransparentKey16` and `ComputePng16ToRgba8`.
- `imageformats.cpp`: `FDecodedImageTexture`, a picture a decoder turns into palette indices, drawn paletted
  through the game palette and in true colour through its own; `AnmTexture_TryCreate` and
  `StartupPageTexture_TryCreate`.

## In-engine hooks

- `textures/texture.cpp`: the ANM and startup loaders after TGA and before raw pages, UZDoom's order.
- `textures/rawpagetexture.cpp`: `CheckIfRaw` asks `ComputeLooksLikeRawPage`.
- `textures/pngtexture.cpp`: `ComputePngFormatSupported` takes 16-bit files; `ReadRows` reads a 16-bit
  picture's rows and hands them on as 8-bit RGBA (`RowType`), with its tRNS key read in the constructor.
- `m_png.cpp` `M_ReadIDAT`: 16-bit rows, two bytes a sample, and interlaced passes of 6- and 8-byte pixels.
- `CMakeLists.txt`: `imageformats.cpp` in the engine's sources.
