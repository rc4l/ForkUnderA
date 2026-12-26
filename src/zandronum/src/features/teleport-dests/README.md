# Teleport exits

A teleport by sector tag looks for a `TeleportDest` in each tagged sector. The search walked every
thinker in the level, once per tagged sector, so a map that teleports thousands of monsters spent
much of its tic there. This feature keeps the level's exits in a list instead.

- `FirstIn(sector)` gives the first exit in a sector, in the order a `TThinkerIterator` meets them, so
  the exit chosen is the one the search chose.
- The list is made at the first question and forgotten whenever an exit joins, leaves or changes
  thinker list, since each can change that order.
- An exit that moves to another sector needs no notice: its sector is read at each question.
- `computation/ordercache_compute.h` holds the list's logic, tested without the engine.

## Hooks in the engine

| File | Hook |
|---|---|
| `p_teleport.cpp`, `SelectTeleDest` | asks `FirstIn` for a teleport by tag alone |
| `p_mobj.cpp`, `AActor::StaticSpawn` | `NoteChanged` once the actor exists |
| `p_mobj.cpp`, `AActor::Destroy` | `NoteChanged` |
| `dthinker.cpp`, `DThinker::ChangeStatNum` | `NoteChanged` for an actor, asked by `StaticType` as constructors come here |
| `dthinker.cpp`, `DThinker::DestroyAllThinkers` | `Forget` |
| `dthinker.cpp`, `DThinker::SerializeAll` | `Forget` after a load |
