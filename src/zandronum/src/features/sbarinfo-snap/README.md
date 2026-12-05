# features/sbarinfo-snap

An SBARINFO image whose art is finer than the virtual units it covers (a TEXTURES `XScale`/`YScale`
above 1, such as MM8BDM v6c's 32x32 portraits in an 8x8-unit box) starts on a whole screen pixel.

Below four pixels a unit (1366x768 maps the 320x200 bar at 3.2 by 3.84) such a picture must drop art
pixels, and which ones it drops follows the fraction of a pixel it starts at. MM8BDM's horizontal
HUD draws the portrait at (186,184) and its vertical HUD at (20,0), so the same face showed different
pixels in each (227 of 750 at 1366x749). With the drawn corner on a whole pixel, a picture samples the
same art pixels wherever it is drawn. Plain 1x art (bars, frames, numbers) keeps its exact start, so
its seams with its neighbours do not move.

The corner rounds to the first pixel the exact box already covers (a start exactly on a half keeps the
pixel whose centre sits on it, as at 800x600's 2.5 pixels a unit), so the start edge never moves. The
far edge can: a snapped picture is the same size everywhere, while its exact box rounds to a pixel more
or fewer by where it starts, so 1x art flush against its right or bottom can be overlapped, or left a
gap, by one pixel. MM8BDM at 1366x768 draws the portrait 26x31 in both HUDs where the exact boxes were
26x30 and 25x31, so the horizontal one reaches one row below the health bar beside it.

- `computation/hudsnap_compute`: `ComputeHudSnappedStart`, the rounded start along one axis, and
  `ComputeHudSnappedClip`, a clip edge moved with it so a clipped picture (a `DrawBar`) cuts the same art.

## Hooks

- `g_shared/sbarinfo.cpp`: `DSBarInfo::SnapFineArtStart`, called by `DrawGraphic` after the scaled
  bar's `VirtualToRealCoords` and after the full-screen offsets' alignment. The scaled bar places its
  clip edges before the snap, so they move by the same shift; the full-screen branch places its own
  after it.
