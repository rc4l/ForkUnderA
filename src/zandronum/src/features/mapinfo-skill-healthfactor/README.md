# mapinfo-skill-healthfactor

Skill `HealthFactor` — scales what a player's health pickups heal (at least 1), as UZDoom's `P_GiveBody`
does; a monster's spawn health is left to `MonsterHealth` and `FriendlyHealth`.
- **Provenance:** uzdoom@f7cdb28eac · **Class:** PORTABLE
- **Hooks:** `g_level.h` (FSkillInfo::HealthFactor, SKILLP_HealthFactor); `g_skill.cpp` (default FRACUNIT, `healthfactor` parse after its `=`, G_SkillProperty, operator=); `g_shared/a_pickups.cpp` P_GiveBody (a player's positive pickup, through `ComputeHealthPickupAmount`).
- **Computation:** `computation/healthfactor_compute` (`ComputeHealthPickupAmount`), tested in `healthfactor_compute_test.cpp`.

## Conformance
```
skill zxhf { HealthFactor = 0.5 }
```
Load a ZMAPINFO with this; on skill `zxhf` a Stimpack heals 5, and monsters keep their spawn health.
