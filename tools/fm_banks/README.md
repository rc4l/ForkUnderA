# Bundled FM banks

The instrument banks the ADL (`.wopl`) and OPN (`.wopn`) MIDI synths can pick through `adl_custom_bank` and `opn_custom_bank`. Every build copies them to `fm_banks/` beside the binary, where the `SoundfontSearch.Directories` default finds them.

- Source: UZDoom's `fm_banks/` at commit `e80264406d2f6d6f4995a387dd2e39aabaa350d2`, unmodified.
- Licences: each bank's own readme (`*-readme.txt` or `*.txt`), which ships beside it.

`xg.wopn`, the OPN synth's default bank, is also packed into the engine's own pk3 (`src/zandronum/wadsrc/static/xg.wopn`), as UZDoom packs it.
