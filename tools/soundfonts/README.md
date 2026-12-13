# Bundled soundfont

`GeneralUser-GS.sf2` is GeneralUser GS v2.0.3 by S. Christian Collins, the soundfont FluidSynth plays MIDI music with by default. Every build copies it to `soundfonts/` beside the binary, where `fluid_patchset` finds it when the player has set none.

- Source: https://github.com/mrbumpy409/GeneralUser-GS at commit `684543d5e5efaef08d02be50dcda8d552478fa60`
- SHA-256: `9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe`
- Licence: `GeneralUser-GS-LICENSE.txt`, which ships beside it.

It was picked over MuseScore General for load cost: the engine builds a FluidSynth device for each song, and this font loads in about 50 ms and 60 MB, where MuseScore General's `.sf3` takes over 5 s and 230 MB.
