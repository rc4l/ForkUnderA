# Font formats

UZDoom's folder, sheet and hex fonts, made into FUA's `FFont`.

- **Folder fonts**: `fonts/<name>/` holds one picture per glyph, each named by its code point in hex (`0041.png` is `A`). A `font.inf` lump in the folder sets `Kerning`, `Scale`, `SpaceWidth`, `FontHeight`, `CellSize`, `MinLuminosity`, `MaxLuminosity` and `TranslationType` as in UZDoom.
- **Sheet fonts**: a folder whose `font.inf` gives `CellSize w, h`. Each picture is cut into cells from its own code point on, left to right and then down.
- **Hex fonts**: `NewConsoleFont` and `NewSmallFont`, drawn from `newconsolefont.hex` in the engine pk3 the way UZDoom's `hexfont.cpp` draws them. That file is UZDoom's (GNU Unifont glyphs), cut down to the glyphs FUA can show.

A font name now finds, in this order (UZDoom's rules): a FON1/FON2 lump, unless a later file has a folder of that name; a picture, unless a later file has the folder; then the folder. `SmallFont`, `SmallFont2`, `BigFont` and `ConsoleFont` take a mod's folder too, ahead of FUA's own lump chains.

## Limits

- FUA's text is single-byte Windows-1252 (ASCII plus 128 more), not UTF-8 as UZDoom's is. A glyph is used when its code point is one of the 256 a byte shows; others are ignored. A sheet that spans 0x80-0x9F moves those cells to their Windows-1252 code points when nothing else holds them.
- For that reason `newconsolefont.hex` keeps only those 222 glyphs, 8.4 KB of UZDoom's 3.7 MB file, which also keeps startup from parsing ~57,000 glyphs no string could reach.
- Future work: UTF-8 text (strings, LANGUAGE, ACS, the console and what the network sends) would let these fonts show all of Unicode. The full `newconsolefont.hex` then drops in unchanged, and `ComputeByteGlyphs`' byte table goes away.
- `font.inf`'s `Altfont` and `LowercaseLatinOnly` are read but have no effect.
- FUA's own console font is unchanged; `NewConsoleFont` is used only where something names it.

## Computation

- `computation/fontinf_compute`: parses `font.inf`.
- `computation/fontglyph_compute`: folder keys, glyph code points, the byte each glyph lands on, sheet cells, font heights, space widths, and which source wins.
- `computation/hexfont_compute`: parses `.hex` and draws the two hex fonts' glyphs and greys.

## Engine hooks

- `v_font.h`: `FFont::TranslationType` (0 standard, 1 console colour ramps), and `V_GetFont`'s `fontlumpname` parameter.
- `v_font.cpp` `V_GetFont`: picks the single lump, picture or folder with `ComputeFontSource`.
- `v_font.cpp` `LoadLuminosityTranslations` and the paletted `LoadTranslations`: use `TranslationParms[TranslationType]`.
- `v_font.cpp` `V_InitFonts`: indexes `fonts/`, makes the hex fonts after `V_InitCustomFonts`, and tries `V_GetFont` for the four standard fonts.
- `CMakeLists.txt`: `fontformats.cpp` in the engine's sources.
- `wadsrc/static/newconsolefont.hex`: the hex glyphs.
