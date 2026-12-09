# ID24 line specials

ID24's (Legacy of Rust's) Doom-format line specials that UZDoom lacks, after the ID24 specification with Woof!'s `p_spec.c` as the
reference implementation:

- **2048-2056**: offset the tagged sectors' floor and/or ceiling texture by the line's direction (x against `dx`, y along `dy`), turn it
  back by the line's angle, or both, once as the map loads. `xlat/doom.txt` makes each a `Static_Init` of `Init_ID24FlatTransform`
  (2048, past a byte so no Hexen-format map can name it) with a mask of the parts in argument 2 (`ComputeFlatTransform`).
  Clients apply it too, as the map they load, so a late joiner's planes agree and the saved baseline (`SavedFloorXOffset` and the
  rest) already holds the result.
- **2082-2086**: Boom's 48 and 85 and MBF21's 1024-1026 for both sides of the wall, the back side's x reversed so the texture moves
  the same way seen from either side. The xlat entries pass `SCROLL_BOTHSIDES` (2048) as the scroller's spare argument
  (`ComputeScrollsBackSide`). Scrollers stay server-side; a client gets the back side's scroller as it gets any other.

## In-engine hooks

- `p_lnspec.h`: `Init_ID24FlatTransform` in `staticinit_t`.
- `p_spec.cpp`: the `Static_Init` case calling `ApplyFlatTransform`; `Scroll_Texture_Left`, `Scroll_Texture_Right` and
  `Scroll_Texture_Offsets` adding the back side's scroller.
- `wadsrc/static/xlat/defines.i`: `Init_ID24FlatTransform` and `SCROLL_BOTHSIDES`; `wadsrc/static/xlat/doom.txt`: 2048-2056 and
  2082-2086.
- `CMakeLists.txt`: `id24specials.cpp` in the engine's list.
