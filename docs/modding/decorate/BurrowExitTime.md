**[Actor](https://zdoom.org/wiki/Classes:Actor)** property

`BurrowExitTime tics`

# BurrowExitTime

## Availability

> **ZandroX only.** Does not exist in Zandronum 3.2.

## Usage

How many tics a [burrowing](Burrowing.md) projectile takes to come from the moment its front reaches the
far face to being wholly out. Default is `0`, which comes out at its own flight speed.

It strikes what it touches while it comes out, so a long exit time makes a slow, dangerous emergence.

ACS reads and sets it as `APROP_FUA_BurrowExitTime` (59); a change reaches burrows started after it.

## See also

- [BurrowEnterTime](BurrowEnterTime.md)
- [Burrowing](Burrowing.md)
