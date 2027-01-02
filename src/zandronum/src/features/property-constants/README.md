# property-constants

A DECORATE integer property takes constant names as well as numbers, so a mod can write flags by name where it used to bake their sum:

```
const int DMG_FIRE = 32;
enum { DMG_MAGIC = 8, DMG_SPELL = 1024 };

actor FireBolt
{
	Stamina DMG_FIRE | DMG_MAGIC
	Accuracy (3 << 15) | DMG_SPELL
}
```

- A term is a number, a constant's name (global, an enum's, or one declared in the actor or a parent), or a constant expression in parentheses.
- Terms join with `|`. Other operators need the parentheses, since a value followed by a `-FLAG` line would otherwise read as a subtraction.
- Every integer property (`I` in its definition) takes it: Stamina, Accuracy, Health, Mass, Inventory.Amount and the rest.
- An empty string is 0, as Zandronum and UZDoom read it; released mods write `PoisonDamage ""`.
- A name that is unknown, not a constant, or a float constant is a DECORATE error naming it.

UZDoom's DECORATE takes only numbers here (its ZScript takes constants), so a mod that uses this loads only in ours.

## Files

- `computation/propertyconstants_compute`: `ComputePropertyConstantProblem`, why a name cannot give the value, and `ComputeIsEmptyPropertyNumber`, whether a term is the empty string, tested.

## In-engine hooks

- `thingdef/thingdef_parse.cpp` `ParsePropertyParams`: the `I` parameter is read by `ParseIntPropertyValue` and `ParseIntPropertyTerm` in place of `MustGetNumber`.
