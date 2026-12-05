**[Actor](https://zdoom.org/wiki/Classes:Actor)** property

`BurrowCount value`

# BurrowCount

## Availability

> **ZandroX only.** Does not exist in Zandronum 3.2.

## Usage

How many times a [burrowing](Burrowing.md) projectile may burrow in its life. Default is `0`, unlimited.

Once spent, it meets geometry as if it had no burrow flags: it explodes, or a bouncer bounces. A dead end
dug into with [`+BURROWDEADENDS`](BURROWDEADENDS.md) counts as a burrow.

`BurrowsDone` reads how many it has started. ACS reads and sets the limit as `APROP_FUA_BurrowCount` (60).

## Examples

Through one wall, then it goes off on the next:

```
    +CANBURROWWALLS
    BurrowCount 1
```

## See also

- [Burrowing](Burrowing.md)
- [BurrowDistance](BurrowDistance.md)
