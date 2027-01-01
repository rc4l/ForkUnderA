# The level edits' showcase

Ten maps whose geometry scripts change while you play, in one pk3 that needs only Freedoom 2 or Doom 2 and an engine with `features/level-edit`:

```
forkundera -iwad freedoom2.wad -file level-geometry-showcase.pk3 +map MAP07
```

| Map | What changes | How to see it |
|---|---|---|
| MAP01 | A raft of real floor crosses the nukage and an island turns, with monsters on both | starts by itself |
| MAP02 | A corridor's walls, split into many pieces, swell in and out | starts by itself |
| MAP03 | Rockets dig pits in the floor and dents in the walls | take the launcher and fire |
| MAP04 | A round arena closes in, pushing the monsters at its wall, and lets go | starts by itself |
| MAP05 | A maze of 25 turning walls | starts by itself |
| MAP06 | Steps grow out of the floor up to a ledge | starts by itself |
| MAP07 | Two platforms with 3D floors meet over 3D floor water, then go back | use a switch post |
| MAP08 | A platform made of nothing: a control sector and a 3D floor added in play, carrying barrels and you | use the switch post |
| MAP09 | What not to do: platforms moved into another sector, which the engine refuses | starts by itself |
| MAP10 | A train of three cars on a loop with three stations, built of sectors and 3D floors | starts by itself; walk in at a station |

Every edit is refused in a netgame for now, so there the maps stand still.

`showcase.mjs` builds the maps and `node showcase.mjs` writes the pk3 again. The scripts beside it compile with `zt-bcc -target fua -i <zt-bcc>/lib show.bcs show.o`, from a zt-bcc that has these functions; MAP10's is `../train.bcs`.
