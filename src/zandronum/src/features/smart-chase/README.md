# smart-chase

Flow maps that lead monsters to the players round walls, through doors and narrow gaps, in place of a
chase that only ever tries the way straight at its target.

| `sv_fua_smartchase` | Who follows the maps |
|---|---|
| 0 | nobody |
| 1 (default) | monsters with `+FUA_SMARTCHASE` |
| 2 | every monster but those with `+FUA_NOSMARTCHASE` |

A map or a mod can choose for itself, and the first of these that says something decides (`ComputeSetting`):

1. The map's MAPINFO: `fua_smartchase = 0`, `1` or `2`. A `defaultmap` block gives it to every map after it.
2. MAPINFO's `gameinfo` block, with the same key, for every map of the mod that does not choose.
3. The server cvar, for maps and mods that say nothing.

Without a follower no map is made. Nothing is sent to clients: the maps live on the server, and a monster reaches
clients by its position as before.

## How a monster follows a map

`Turn` runs where the plain chase would pick a direction, and `Step` on each chase call's movement.

- **When the plain chase stays:** the target is no living player, the monster flees, strafes or walks to a goal,
  stands still (`Speed` 0 at that moment), climbs less than 24 units, no size group fits it, no route
  leads to the target, or the plain walk is open all the way there (`ComputeStraightClear`).
- **Direction:** those that get closer, the plain chase's own picks first where the map agrees, then the others from
  a random one on, turning right round last (`ComputeDirOrder`). One re-plan in eight goes the plain way instead, for
  a few calls.
- **Legs:** a direction is kept while the map still leads that way (`ComputeRun`). Where it ends the monster looks
  again and turns, leaving `movecount` alone, so it attacks at the plain chase's pace. Where the plain walk has become
  open by then, it goes back to that.
- **Narrow gaps:** where only part of an edge is free, it walks to the crossing point first, by a step bent at most an
  eighth of a turn or shorter than usual, never longer than its `Speed` (`Bend` in `P_Move`).
- **Blocked:** when every way is taken by others, see the next section; else the plain chase picks among all eight, for a
  few calls. When something else refused them all, the map is wrong there and is left alone for four re-plans.

Its draws come from a random stream of its own, `FuaSmartChase`.

## Crowds

`MeetCrowd` (`crowd.cpp`) runs when other monsters took every way the map gave. It deals only with others on a route
to a living player, within 384 units of its target it does nothing, and a monster without a route never comes here, so
teleport closets empty as before.

- **Who goes first:** the nearer by the map, else the one with less far to go to its next crossing, else the lower
  number in the pool, so two always agree (`ComputeGoesFirst`). One that does not go first is left to the plain chase.
- **Right of way:** one that goes first, refused three times running by the same monster and held up for a second, asks it
  to give way. That one shifts along an axis, by the shortest way that clears the place asked for and no further
  (`ComputeShift`, `ComputeRoomTo`), never through that place, then stands until the other is past, two seconds at the most. Whoever is in the way of
  its shift is asked in turn, four deep, and one that finds no room says so, which sends the asker another way.
- **Waiting for it:** the asker stands still for up to 20 tics, and moves again as soon as any of those in its way moves,
  dies or goes, a new map gives it another way, it is hurt or pushed, or its target changes or comes near
  (`ComputeStillWaits`).
- **Attacks go on:** only movement stops, and `movecount` keeps going round.

What is known of a monster in a jam lives in a pool, `FuaJam` its place there: from its first refusal until it is a cell
away or gone. Nobody holds a pointer that outlives the actor (`Noted`). Draws come from `FuaSmartCrowd`.

Six packed closets of mixed monsters over 16 runs, so 96 doors. One run says little: the same rules left 3 to 160 in all.

| | Left inside after 60 s | Doors still jammed |
|---|---|---|
| The plain chase, no maps | 10.9 | 51 |
| Maps alone | 13.6 | 43 |
| Right of way | 6.1 to 8.4 in five such sets | 27 to 37 |
| With stuck monsters standing still behind others too, since removed | 9.4 to 11.0 in three such sets | 30 to 39 |

Standing still saved no time either: with Complex Doom it cost 0.8 ms a tic more than right of way alone.

## How a map is made

- **Cells:** the level is a flat grid of 32-unit cells. A cell stores one byte: the directions of the
  eight a walker can leave it by.
- **Edges, not cell middles:** a step between two cells is open when some part of their shared edge is
  free once every wall is widened by the walker's radius. The middle of that part is kept as the place to
  cross, so a door barely wider than the monster is found wherever it falls on the grid.
- **Walls:** a line is one when it is one-sided, blocks monsters, sends them elsewhere (a teleport line
  leaves the area by definition), has a floor steeper than 45 degrees beside it, ends a ramp
  this size cannot get past (`ComputeRampStops`, unless `features/monster-stairs` is on), rises more than 24 units, or
  leaves too little headroom. A door that
  monsters open counts by the height it opens to. A solid middle texture (`3dmidtex`) is one unless the walker
  fits under it or can climb it.
- **Steep stairs:** Doom refuses a walker a place where its box spans more than 24 units of floor, so two
  steps too close together for its width are a wall where it would cover both (`ComputeStepPairs`), unless
  `features/monster-stairs` is on.
- **Sizes** (`kSizeGroups`): walkers of radius 31, 48 and 64, all 64 tall, those of 47 and 128, both 110 tall, for bosses,
  and flyers of 31 by 64. A monster too large for all has no map. See "Sizes on demand".
- **Flyers:** a line stops one only where there is less than its height between floor and ceiling, or where it blocks monsters
  or flyers, and two lines together where one's floor and the other's ceiling leave less. Steps, drops and slopes count for
  nothing, and the engine floats it up or down to an opening's height itself.
  Over 3D floors a flyer goes by the walkers' layers, so a way that leads only through the air between two stories is not known.
- **Pockets:** each 2 by 2 block is split into the parts of it that connect inside, which is the level's
  coarse map. It never joins two places a wall parts.
- **Close calls:** no way that fits is ever missed, but a pinch inside a single cell can pass for one when it is up to some 8
  units too narrow to a side (`AreasMatchABruteSearch`). A monster led there finds only walls and leaves the map alone for a
  while.
- **Areas:** parts of the level linked to one another share a number, so a monster in a closed teleport
  closet is known to have no way to a player without any search. When something moves, places it links are joined
  at once (`Areas::Reread`), and a new numbering in what the maps leave of the budget (`Areas::Run`) finds the ones
  it parted. Until then a monster cut off costs a search that finds nothing.
- **Three maps:** round each player a close one over cells, some 1300 units' walk out, and a wide one 4096 units out; and
  one of the whole level over pockets. The two wider ones are built only while some monster is on none of the closer ones.

`Tick` spreads a refresh over tics by a budget of cells, and a finished map replaces the old one.

## Sizes on demand

A size costs its reading of the level, and another round everything that moves, so only sizes in use are read (`Reading`).

- **As the level starts:** the smallest, which learns the players' ways from the first tic on, and those of the monsters
  that are there, awake or not.
- **Later:** a size a monster asks for is read a part a tic (`ReadOn`), and the plain chase leads until it is done.
- **Penned bosses:** mappers put bosses on pedestals and behind lines that block monsters. The two boss sizes are read only once
  a boss has room to walk about: 33 by 33 cells round it are read, and one that fits nowhere there, or gets to fewer than 150 cells
  and not to the edge, is penned (`ComputePenned`). It is not asked about again until something near the pen moves or some line's
  blocking changes (`OpenPens`).
- **Let go:** a size nobody asked for in a minute is dropped, unless a monster of it still lives (`LetSizesGo`).

## What keeps it cheap

- **Close often, wide seldom:** the close map is made anew at every refresh, 8 tics at the least, and the others at every
  fourth, or the second when a monster stands where they know nothing. An old one still leads to where the close one begins.
- **Nothing twice:** a map whose player stands where it did, over links that did not change, is kept (`StillGood`), so
  standing still costs nothing.
- **Going on only onward:** a cell with all eight ways open spreads on only in the directions it was reached by (`Onward`),
  since other cells reach the rest as soon. The distances are the same as with all eight.
- **Only for those who need it:** a monster that walks straight at its target is not noted, and one whose area is not its
  target's asks again only once a way opened or a player came to an area it was not in lately (`Group::Openings`), its
  target is another player or it teleported, else at one re-plan in 16.

## Ways learnt from the players

Two things the level's lines do not show join the maps once a player went that way (`ways.cpp`, `ways_compute.h`):
bridges made of actors, and teleport lines that send monsters too.

- **Noticing:** the server keeps where each player walked, a place every 12 units (`Trail`). A walk from one place the maps
  know to another is news when the player stood on something they do not show in between, or when they do not link the two.
  A teleport line is news when a player crossed it, it still works and monsters may use it (`PlayerCrossed`).
- **Who learns:** walkers, of every size that is read. A flyer has no such ways.
- **Trying it:** a follower's own body, as wide as its size group and touching nobody, is tried along the walk with the
  engine's position check, 48 places a tic, up to 24 units to a side of the player's (`TryWays`). Only the places it
  could stand at, 24 units up or down at the most from one to the next, become a way, and a refused walk is left alone for 30 seconds. A
  bridge leads both ways, a teleport line one. Pads are often as wide as one monster, so the smallest size also tries
  narrower and lower bodies, and a way serves the monsters up to the body that fitted (`kBodies`).
- **In the maps:** a way is one more step of the floods, from its end to its beginning (`Jumps`), so every monster that
  gets somewhere sooner by it goes there. Each size keeps the newest 32.
- **On it:** a monster steps from place to place, past others along one axis, and waits where it cannot. At a teleport line
  it crosses wherever it stands, once nobody stands where it leads. One left behind it in a dead end is sent from there. A landing
  spot taken for 5 seconds rests the way for 10, and the plain chase has its walkers (`ComputeWaitsForLanding`).
- **Checking a level:** `fua_dev_smartchase_do lines` tries every teleport line monsters share and says what stops them.
- **Off again:** a way that found only walls 12 times running is dropped, and so is one whose line sends monsters nowhere any more.
- **A player on a bridge** stands, for the maps, at the last place they knew.

A closet nobody came out of has no such way, so it empties by the plain chase as before.

## Mouths

`SetPassages` (`passages.h`) takes the pairs of joined mouths there are once a tic, such as wormholes. Each is a sphere, and a
walker that goes into one comes out of the other on the opposite side, its heading kept.

- **Eight sides:** each side of a mouth a walker of the size can walk into, and stand where that leads, is one more way in
  the maps (`FindMouthWay`), so they are followed like a teleport line nobody has to show. The pairs are looked at again when one
  moved a cell on, at every eighth tic at the most, and every 5 seconds in case something else there moved. The first eight
  pairs of a level are used.
- **Who goes through:** walkers the maps send there (`GoThrough`, and `PassMouth` for `A_fua_Chase`). Any other monster walks past
  or through a mouth as if it were not there, and nobody wakes, sees or attacks through one.
- **Waiting:** one stays within the mouth while somebody stands where it comes out, with the same patience as at a teleport line.
- **Moving mouths:** their ways go along each tic (`ComputeWaysMoved`). Each look that ends in other cells spreads the maps anew.
- **Fast mouths:** one that moves faster than a monster walks is followed from behind, so the last of a group may take long.
- **Infighting:** a monster angry at another one that went through gets the plain chase, as anybody whose target is no player does.
- Flyers do not use them yet.

## What moves

Everything that moves is read again at the next refresh, only round where it moved.

- **3D floors:** a solid one makes another story of its sector. Stories lie on up to four layers of the grid
  (`kMaxLayers`), each showing one story of every sector, spread so that places a walker can step between share a layer
  (`ComputeLayers`). Past the first, a layer is read only within three cells of where it differs. Cells that show one
  place on several layers are joined at no cost (`Grid::twins`), and a monster looks at all of them. A 3D floor keeps
  its layer while it moves. A level without any has one layer and pays nothing.
- **Polyobjects:** their lines are walls where they stand, those with two sides when the room they were drawn in stops a
  walker there (`ComputeOver`). Monsters cannot open them.
- **Lifts:** while a platform that comes back runs, each line of it is judged at the stop nearest to the floor beside
  it, so both stops are linked. Stepping on and off costs `kLiftWait` each, and a monster it is not there for waits
  as it does for another in its way. A platform that stays where it goes, and one not running, is read as it stands.

## Tools

All are dev-mode tools left out of public builds.

- `fua_dev_smartchase` builds the maps for every monster and counts what they would tell it, turning only followers.
- `fua_dev_smartchase_trace <tid>` prints each choice of the monsters with that TID, and what they ask of each other.
- `fua_dev_smartchase_crowd 0` turns right of way off.
- `fua_dev_smartchase_ways 0` learns no ways from the players.
- `fua_dev_smartchase_passage <x1> <y1> <x2> <y2> [radius] [swing] | off` joins two mouths for walkers alone, the first swinging to and fro.
- `fua_dev_smartchase_budget`, `_refresh`, `_players` and `_early` set the cells a tic may settle, the tics between two
  refreshes, the players to build for, and whether a map ends once every monster using it is reached.
- `fua_dev_smartchase_times` times each chase call and look and checks each walk for `stats`; it costs more than what it
  measures, so it is off when a total is taken.
- `fua_dev_smartchase_do stats | reset | walk [count] [spots] | check [floors] | dump <file> [group]`: costs and
  answers, a walk of the routes to the players (or to random monsters' places) with the engine's own position
  check, links read again after random floors move against a full reading, and the distances for a picture.

## In-engine hooks

- `p_tick.cpp`, `P_Ticker`: `Tick`, before the thinkers.
- `p_setup.cpp`, `P_FreeLevelData`: `ForgetLevel`.
- `p_map.cpp`, `P_ChangeSector`: `SectorMoved`, which marks the sectors its 3D floors are in too.
- `po_man.cpp`, where a polyobject moved or turned: `PolyMoved`.
- `p_spec.cpp`, `P_ActivateLine`: `PlayerCrossed`.
- `p_spec.h`: `DPlat::GetType`.
- `p_lnspec.cpp` and `p_acs.cpp`, where a line's blocking changes: `LinesChanged`.
- `features/fine-chase`: `A_fua_Chase` plans by these maps and settles its jams by `Step` and `P_NewChaseDir`; `Follows` counts its walkers without the flag.
- `p_enemy.cpp`: `Turn` in `P_NewChaseDir`, `Holds` and `Step` for `P_SmartMove` in `A_DoChase`, `Bend` in `P_Move`, and `NoteWalk`.
- `p_map.cpp`, `P_TeleportMove`: clears `FuaRoute`, and what `A_fua_Chase` was headed for (`finechase::Moved`).
- `p_mobj.cpp`, `AActor::Destroy`: `Forget`.
- `g_level.h` / `g_mapinfo.cpp`: `level_info_t::fua_smartChase` and its map option; `gi.h` / `gi.cpp`: `gameinfo_t::fua_smartChase` and its key.
- `actor.h`: `FUAF_SMARTCHASE`, `FUAF_NOSMARTCHASE`, `FuaRoute` and `FuaJam` (beside the chase counters, the memo index of `features/chase-trim`
  cut to 16 bits for it).

## Files

`smartchase.cpp` builds the maps, `world.cpp` reads doors, 3D floors and lifts for it, `follow.cpp` turns monsters by
them, `ways.cpp` learns ways from the players and finds those through mouths, `crowd.cpp` settles them with each other, `follow.h` holds what those two share, `tools.cpp` holds the dev tools and `maps.h` what they share.

## Not read

- Bridges made of actors no player walked over yet.
- Middle textures scrolled up or down by a script, and bridges made of them over a deeper floor.
- Slopes along a line: its heights are those at its middle.
- 3D floors moved as lifts: read where they stand at each refresh, without linking their stops.
