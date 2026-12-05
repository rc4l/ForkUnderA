**[Actor](https://zdoom.org/wiki/Classes:Actor)** property

`BurrowDistance value`

# BurrowDistance

## Availability

> **ZandroX only.** Does not exist in Zandronum 3.2.

## Usage

The thickest solid a [burrowing](Burrowing.md) projectile gets through, in map units, measured face to face
along its path. Default is `128`.

`0` means as far as the engine looks, 4096 units.

A wall thicker than this, at the angle the projectile meets it, is not entered: the projectile explodes at
the face, or with [`+BURROWDEADENDS`](BURROWDEADENDS.md) digs in this far and dies there.

A slanted shot crosses more solid than a straight one: a 64-thick wall met at 60 degrees from its normal
is 128 units of path.

ACS reads and sets it as `APROP_FUA_BurrowDistance` (57).

## See also

- [Burrowing](Burrowing.md)
- [BurrowCount](BurrowCount.md)
