# Hiding HUD parts

## Availability

> **ZandroX behaviour.** `fua_SetHudHidden` exists only on ZandroX; elsewhere it does nothing and returns 0, so
> the engine's HUD parts simply stay on screen.

| Number | Function | Returns |
|---|---|---|
| 24080 | `fua_SetHudHidden(int parts)` | the parts that were hidden before the call |

| Part | Value | Hides |
|---|---|---|
| `FUA_HUD_COOPINFO` | 1 | the teammates' names, health, armour and weapons down the top corners in co-op and team games |
| `FUA_HUD_TARGETNAME` | 2 | the name, and the details, of the player or monster under the crosshair |

zt-bcc declares them for `-target fua`; ACC takes them from [`fua.acs`](fua.acs).

## Usage

A menu built from HudMessages shares the screen with text the engine draws on its own, which no HudMessage
can move. `fua_SetHudHidden` hides those parts while the menu is open:

```
int was = fua_SetHudHidden( FUA_HUD_COOPINFO | FUA_HUD_TARGETNAME );   // the menu opens
...
fua_SetHudHidden( was );                                                // the menu closes
```

- **The call sets the whole list.** Each call hides the parts it names and shows every other one; `0` shows
  them all again.
- **It returns what was hidden before,** so a menu that opens over another hands that one's parts back when it
  closes.
- **Only the machine running the script changes.** Nothing is sent over the network, and other players keep
  their HUD as it was.
- **It never sticks.** A map change, a new game, a loaded savegame or a connect to a server shows every part
  again, and savegames don't keep it. A menu script that dies with the menu open costs the player their co-op
  info until the next map at most.
- **It only hides.** A player's `cl_drawcoopinfo 0` and a server's `sv_nocoopinfo` still turn the co-op info
  off; a script can't turn it on.
- To draw over the co-op info instead of hiding it, use the
  [`HUDMSG_LAYER_FUA_TOP`](HudMessage_layers.md) layer; a menu can do both.

## Online

- **Call it from a `clientside` script.** A server's own scripts have no HUD, and there the call does nothing
  and returns 0.
- **A clientside script runs on every client the server starts it on.** To hide one player's HUD from a script
  the server runs with `ACS_ExecuteAlways`, return early on every other client, as the second example does.
- No setting or cheat is involved: what is hidden is the player's own screen.

## Examples

Each example is a whole library: compile it with zt-bcc, add it to `LOADACS` and run its scripts with
`pukename`.

A shop menu: open, it hides the co-op info and the target's name and draws its title on the top layer;
closed, it gives back whatever was hidden before it opened:

```bcs
#library "fuashop"
#import "zcommon.bcs"

int partsBefore;

script "ShopOpen" ( void ) clientside {
   partsBefore = fua_SetHudHidden( FUA_HUD_COOPINFO | FUA_HUD_TARGETNAME );
   SetHudSize( 640, 480, 0 );
   HudMessage( s: "SHOP"; HUDMSG_PLAIN | HUDMSG_LAYER_FUA_TOP, 900, CR_GOLD, 320.0, 60.0, 0 );
   Log( s: "shop open, hidden before: ", d: partsBefore );
}

script "ShopClose" ( void ) clientside {
   int hidden = fua_SetHudHidden( partsBefore );
   HudMessage( s: ""; HUDMSG_PLAIN | HUDMSG_LAYER_FUA_TOP, 900, CR_UNTRANSLATED, 0.0, 0.0, 0.1 );
   Log( s: "shop closed, it had hidden ", d: hidden );
}
```

<!-- example
pukename ShopOpen => /shop open, hidden before: 0/
pukename ShopClose => /shop closed, it had hidden 3/
-->

A script the server starts for one player with `ACS_ExecuteAlways` runs on every client, so each client checks
that the activator is its own player before hiding anything:

```bcs
#library "fuahudme"
#import "zcommon.bcs"

script "HideForMe" ( void ) clientside {
   if ( PlayerNumber( ) != ConsolePlayerNumber( ) ) {
      terminate;
   }
   fua_SetHudHidden( FUA_HUD_COOPINFO );
   Log( s: "co-op info hidden for player ", d: PlayerNumber( ) );
}
```

<!-- example
pukename HideForMe => /co-op info hidden for player 0/
-->

## Best practices

- **Hide only while the menu is up,** and give the parts back on every way out: the close key, the player
  dying, the menu's own timeout.
- **Hand back the returned value** rather than `0`, so two menus or two mods don't show each other's hidden
  parts.
- **Use it for screens that need the space,** such as menus, shops and cutscenes; the co-op info is how
  teammates find each other, so a mod should not hide it for good.

## Implementation notes

[`src/zandronum/src/features/hud-hidden/`](../../../src/zandronum/src/features/hud-hidden/README.md).
