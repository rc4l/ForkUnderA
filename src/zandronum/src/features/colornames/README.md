# colornames

The X11R6RGB lump's colour names, read once into an index. Each lookup used to parse the 750-line table again, which took a launch 0.2 s for the font colours alone.

- `computation/colornames_compute.h`, tested: `ComputeColorNames` reads the table, `ComputeColorByName` looks a name up in any case.

## In-engine hooks

- `v_video.cpp`: `V_GetColorStringByName` keeps the index and rebuilds it when the lump changes.
