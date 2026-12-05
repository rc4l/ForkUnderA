**[Actor](https://zdoom.org/wiki/Classes:Actor)** property

`BurrowEnterTime tics`

# BurrowEnterTime

## Availability

> **ZandroX only.** Does not exist in Zandronum 3.2.

## Usage

How many tics a [burrowing](Burrowing.md) projectile takes to sink from touching a face to being wholly
inside it. Default is `0`, which sinks in at its own flight speed.

After that it crosses the solid at its flight speed, and comes out over
[`BurrowExitTime`](BurrowExitTime.md).

Its sprite is really at the face while it sinks in, so a `Burrow` state can throw debris from there
every few tics.

ACS reads and sets it as `APROP_FUA_BurrowEnterTime` (58); a change reaches burrows started after it.

## Examples

Grinding in for a little over half a second, then punching out:

```
    BurrowEnterTime 20
    BurrowExitTime 3
```

## See also

- [Burrowing](Burrowing.md)
- [Burrow states](Burrow.md)
