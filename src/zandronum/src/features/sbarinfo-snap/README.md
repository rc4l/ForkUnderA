# features/sbarinfo-snap

An SBARINFO image whose art is finer than the virtual units it covers (a TEXTURES `XScale`/`YScale`
above 1, such as MM8BDM v6c's 32x32 portraits in an 8x8-unit box) starts on a whole screen pixel.

Below four pixels a unit (1366x768 maps the 320x200 bar at 3.2 by 3.84) such a picture must drop art
pixels, and which ones it drops follows the fraction of a pixel it starts at. MM8BDM's horizontal
HUD draws the portrait at (186,184) and its vertical HUD at (20,0), so the same face showed different
pixels in each (227 of 750 at 1366x749). With the drawn corner on a whole pixel, a picture samples the
same art pixels wherever it is drawn. Plain 1x art (bars, frames, numbers) keeps its exact start, so
its seams with its neighbours do not move.

- `computation/hudsnap_compute`: `ComputeHudSnappedStart`, the rounded start along one axis.

## Hooks

- `g_shared/sbarinfo.cpp`: `DSBarInfo::SnapFineArtStart`, called by `DrawGraphic` after the scaled
  bar's `VirtualToRealCoords` and after the full-screen offsets' alignment.
