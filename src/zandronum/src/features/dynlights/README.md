# features/dynlights

The dynamic light actors as game data, which the renderer lights by, moved from GL's `gl/dynlights/`.

- `dynlight.h`, `a_dynlight.cpp`: `ADynamicLight` and the Vavoom lights (point, pulse, flicker, sector and
  colour lights, as GLDEFS and DECORATE spawn them), what each touches (`FLightNode` lists on sidedefs and
  subsectors, rebuilt as the light moves), and `listlights`. Moved from `gl/dynlights/`, apart from three
  vectors GL's flats once cached in each light and no longer read, and two changes to relinking, which was
  half of a Sunder MAP14 tic:
  - A pulsing light links at its largest radius, as flickering ones did and later GZDoom does, so it relinks
    only when it moves; it had relinked every tic its size changed (18 lights touching 77 subsectors each a
    tic there). Both renderers light by the current radius (`GetRadius`) and stop at it, so a pulse lights
    what it did, except a surface its larger flood reaches round a corner.
  - A relink finds a light's existing node for a target in an index (`computation/nodeindex_compute`), not
    by walking the light's list for every target it touches, which made a relink of n targets n*n.
  The tic there went from 1.09 to 0.53 ms.
- A light keeps its subsector when `UpdateLocation` finds it at the very point it last looked it up for
  (`computation/lightspot_compute`), instead of a BSP lookup: 81% of ~2,000 updates a tic on Complex Doom's crowd.
- A moving light keeps the surfaces its last relink found until it has moved more than `fua_light_relink_slack`
  map units (default 16, `0` relinks every move) from where that relink put it (`computation/relinkslack_compute`);
  its position and so its shading still follow it every tic. The surfaces decide which a light may touch (GL's walls
  and flats, the backend's light links), and a few units of movement change them at most at the faint edge of its
  reach: recorded on both renderers in an open room and through a doorway, no visible difference even at 64.
  On Complex Doom's crowd, 27% fewer relinks, `lights/link` 1.98 -> 1.57 ms a tic; `lights/relinks_kept` counts them.
- Lights tick after their carriers: `STAT_DLIGHT` is 110, after actors (`STAT_DEFAULT`), their movers and scripts,
  where it was 64, before them.
  - **Before:** a light sat where its carrier began the tic, a tic behind it, except on tics where the carrier
    changed state. Then `ApplyProperties` moved it through `SetOffset` and often relinked it, and the light's own
    tic could relink it again.
  - **Now:** a light is placed once, where its carrier ended the tic. `SetOffset` only sets the offset.
  - **Reapplying:** a state change naming the definition the light already holds leaves it be
    (`ComputeReappliesLight` in `features/gldefs`). That was 85-90% of the reapplies on Complex Doom and DnD.
  - **What forces a reapply:** a new light settings generation (`r_lights_intensity`), or the light having been
    put to sleep with its args cleared.
  - **Old saves:** a save from before holds its map lights at `STAT_DLIGHT_BEFORE`, which `gl_MoveSavedLights`
    moves on load. Attached lights are made again after every load.
- A shrinking light keeps its linked radius until it falls below 75% of it (`computation/linkradius_compute`), with
  `r_lights_size` 1 or more. There, a surface past the drawn radius takes none of the light, so a size that
  changes with its carrier's frames draws as before without walking again.
- A relink marks and sweeps the light's old nodes from `rcNodes`, a list of them in walk order, instead of chasing
  its three lists, and nodes come from a free list emptied when the level's data is freed (`FreeLightNodePool`),
  not from `new` and `delete`. Every node is made and deleted in `a_dynlight.cpp`, which keeps `rcNodes`,
  `rcLinked` and `rcLinkGeneration` in step with the lists.
- Together on the Complex Doom and DnD laps, three and two interleaved rounds: thinkers -2.7% and -3.9%,
  `lights/link` -19% and -20%. The game world traces alike. The light line and `randLight` differ, since a light
  whose carrier went earlier in the tic no longer draws its flicker first.
- `computation/shouldlight_compute`: UZDoom's `ShouldLightActor`, which of a light's GLDEFS flags (`dontlightself`,
  `dontlightothers`, `dontlightactors`) let it light a given actor or particle; `features/levelmesh/pointlight` asks it
  for sprites, models and particles. A decal is lit as UZDoom lights its wall (`ComputeShouldLightDecal`), so a
  `dontlightmap` light leaves it unlit.
- A light class's flags from DECORATE (`+DYNAMICLIGHT.SUBTRACTIVE` and the rest, uzdoom@31fa78d7c9's names, in
  `thingdef_data.cpp`'s `DynamicLightFlagDefs`): `SUBTRACTIVE`, `ADDITIVE` and `DONTLIGHTSELF` on the `flags4` bits
  GLDEFS sets, the others in `lightflags` (scenario `lightflags`, against UZDoom).
- `computation/sectorlight_compute`: a sector light's radius, UZDoom's: the sector's light level times `args[3]` / 8
  (0 meaning 1), capped at 255. A GLDEFS `sectorlight`'s `scale` reaches `args[3]` through `ApplyProperties`, where
  before only a map-placed light's did, so GLDEFS sector lights ignored their scale as Zandronum 3.3's do.
- `computation/spotlight_compute`: UZDoom's spot lights, which light only a cone: full inside the inner angle,
  smoothstep to nothing at the outer. A GLDEFS `spot inner outer` makes one (`LF_SPOT` in `lightflags`), as do map
  things 9840 to 9874 (`SpotLight` and its pulse, flicker, sector, additive, subtractive and attenuated kinds in
  `decorate.z`), whose `BeginPlay` takes the colour out of arg0 (0xRRGGBB) and the cone out of arg1 and arg2 (`ComputeMapLightArgs`, which
  also gives any map light the colour a UDMF `arg0str` names, "red" or "#ff8000"), kept in
  `spotInner` and `spotOuter` (SAVEVER 4532). The render copy aims an attached spot where its carrier faces and a map
  spot by its own angle and pitch; walls and flats take the cone in the scene shader (light kind bit 4, four vec4s a
  light), sprites, particles, models and decals in `features/levelmesh/pointlight`.
  Two parts wait for the netcode update, since a client cannot see what drives them: an attached spot's pitch
  follows its carrier's, which a client gets for monsters and missiles only through `SetActorPitch`, a Warp, a morph
  or a join (so theirs points level there; its yaw is sent), and an ACS change of a map spot's angle or pitch, since
  map lights have no net ID and each client spawns its own.
- `computation/lightheight_compute`: UZDoom's `UpdateLocation` keeps a light 5 units off its carrier's floor and
  ceiling (a map light's own), unless the carrier is `+NOINTERACTION`, so an attenuated light on an item lying on
  the floor still lights it.
- `computation/lightintensity_compute`: a carrier with `+LIGHTMULTALPHA` (`RF2_LIGHTMULTALPHA`, in `renderflags2` as UZDoom) dims its lights by its
  alpha, folded into the render copy's intensity; the server already sends every alpha change.
- `cycler.h`, `cycler.cpp`: `FCycler`, the value a pulsing light (and a GL texture shader) cycles through,
  moved from `gl/utility/`.

- The renderer's point lights, which read the render copy's lights, are `features/levelmesh/pointlight`, so this
  game-side feature never includes the copy that reads it.

The light settings both renderers read are `features/gldefs/lightsettings.cpp`, since changing one remakes the
attached lights there; `dynlight.h` declares them.

GLDEFS' light definitions and their attaching to actors are `features/gldefs`. GL keeps what is GL's: the
light data it uploads (`FDynLightData`, `gl_GetLight`, `gl_lightbuffer`) and `gl_SetDynSpriteLight`. The backend reads the lights'
links itself (`features/hwrender/diligent/dglights.cpp`, `features/sprites/spritebuild.cpp`).

## Through linked portals

On a level with linked portals (`portalGroupsActive`, `features/portals`) a light's walk goes on through the linked lines and
planes its radius reaches (`CollectWaysOn`), and its links in the rooms past them are its own. `ComputeFarPlaceOf` gives
where it stands seen from each such room, which the render copy takes (`LightRecord::farPlaces`) and the backend
uploads as one more light entry a room. Elsewhere the walk is the plain one.

## In-engine hooks

- `g_game.cpp`, `p_setup.cpp`: the light actors, through `dynlight.h`.
- `features/frame/levelrenderer.cpp`, `EndSerialize`: `gl_MoveSavedLights` on load, before the lights attach again.
- `features/gldefs/lightsettings.cpp`: `r_lights_intensity` starts a new light settings generation.

Tests: `computation/*_test.cpp`; `fuactl scenarios lightfollow`, an attached light on a carrier gliding in one
state, which sat 8 units (one tic) behind it before lights ticked after their carriers.
- `CMakeLists.txt`: `a_dynlight.cpp` uses `IMPLEMENT_CLASS`, so it is listed in `add_executable` before
  `zzautozend.cpp`.
