# tic-pain

`PainThreshold` compared with all the damage an actor took in a tic, once, as the tic ends. UZDoom compares each hit on
its own, so a shotgun's pellets never pass a threshold their sum reaches. Modder reference:
[`docs/modding/decorate/PainThreshold.html`](../../../../../docs/modding/decorate/PainThreshold.html).

- **Threshold 0** (nearly every actor): nothing changes. Each hit runs the pain chance as it lands, with the same random calls.
- **Above 0**: `P_DamageMobj` notes the hit and runs no chance. After the thinkers, `EndOfTic` judges each victim's tic once:
  damage at or above the threshold runs the pain chance once, through `P_TriggerPainChance`. Nothing carries into the next tic.
- The hardest hit that may hurt names the damage type and `PainType`. `+PAINLESS` and `DMG_NO_PAIN` damage counts but can't hurt
  alone, in whatever order it lands. `+FORCEPAIN` hurts at once, and the tic then owes no other pain.
- The threshold is read as the tic ends. A victim dead or charging (`MF_SKULLFLY`) by then feels nothing, and a destroyed
  one's hits are dropped (`Forget`). Damage a pain state itself deals belongs to the next tic.
- **Netcode:** only the machine that plays the game notes hits; the pain state goes to clients as any other
  (`SendThingFrame`). `APROP_FUA_PainThreshold` (65) is not sent, since only the server reads it.

**The field's place.** `PainThreshold` moved from the rare-field block (`ZxActorExt`) to the actor: a script that sets it per monster would
otherwise give each one an 800-byte block of its own. It took the four bytes of `fua_seeBlocks`, which moved to the block, so the actor stays
896 bytes. Both are saved where they were, so the save format is unchanged. The hits wait in a list off the actor.

## Hooks

- `p_interaction.cpp`: `P_DamageMobj` (`MayFeelPain`, `PainStateType`, `NoteHit`), `P_TriggerPainChance`'s `stateType` and `felt`.
- `p_tick.cpp`: `EndOfTic` after the thinkers. `p_mobj.cpp`: `Forget` in `AActor::Destroy`, both fields' saves.
- `actor.h`: `AActor::PainThreshold`, `ZxActorExt::fua_seeBlocks`. `p_acs.h`, `p_acs.cpp`: the property.

## Tests

- `computation/ticpain_compute_test.cpp`: which victims a tic hurts, and by which hit.
- `tools/fuactl/scenarios/ticpain.mjs`: posts that count their pains, alone and hosted, with a client comparing each post's state.
