# level-patch

What `features/level-edit` shares with the features that keep something by line, sector, seg or subsector. It includes no other
feature, so any of them may include it without the two reaching into each other.

- `levelpatch.h`: what one change of the level's geometry touched (`LevelPatch`), handed to each of them to bring its own data up to date.
- `spareslots.h`: how many free slots every map's arrays keep for lines, sides and sectors added in play.
- `removedline.h`: whether a line was removed (`IsRemoved`).

No hooks in the engine of its own.
