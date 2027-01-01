/*
** version.h
**
**---------------------------------------------------------------------------
** Copyright 1998-2007 Randy Heit
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#ifndef __VERSION_H__
#define __VERSION_H__

const char *GetGitDescription();
const char *GetGitHash();
const char *GetGitTime();
const char *GetVersionString();
// [rc4l] The full `git describe` of this build ("v0.1.19-29-gde55d35"), i.e. OUR version rather
// than Zandronum's. Separate from GetGitDescription(), which returns the 12-char hash the crash
// reporter uses to name symbol assets -- changing that would break crash symbolication.
const char *GetFuaDescribe();
// [BB]
const char *GetVersionStringRev();
// [rc4l] This engine's own release tag ("v0.1.29"), as opposed to the Zandronum version above.
const char *GetFuaVersionTag();
int GetRevisionNumber();

/** Lots of different version numbers **/

#define GAME_MAJOR_VERSION 3
#define GAME_MINOR_VERSION 1
// [rc4l] Our release, not the Zandronum release we forked from. This is the string a client sends on
// connect and a server rejects it over, so builds that are not interchangeable must not claim to be.
// Set by src/zandronum/CMakeLists.txt; the fallback is for builds that bypass our CMake.
#ifndef FUA_GAMEVER_STRING
#define FUA_GAMEVER_STRING "3.2.1"
#endif
#define GAMEVER_STRING FUA_GAMEVER_STRING
#define DOTVERSIONSTR GAMEVER_STRING
#define VERSIONSTR DOTVERSIONSTR

// [BB] The version string that includes revision / compatibility data.
#define DOTVERSIONSTR_REV DOTVERSIONSTR "-r" HG_TIME

// [BC] What version of ZDoom is this based off of?
#define	ZDOOMVERSIONSTR		"2.8pre-441-g458e1b1"

/** Release code stuff */

// Please maintain the existing structure as much as possible, because it's
// used in communicating between servers and clients of different versions.
#define BUILD_OTHER			0
#define BUILD_RELEASE		1
#define BUILD_INTERNAL		2
#define BUILD_PRIVATE		3

// [RC] Release code ID for this build.
#define BUILD_ID			BUILD_RELEASE
#define BUILD_ID_STR		"Release" // Used in the exe's metadata.

// Version identifier for network games.
// Bump it every time you do a release unless you're certain you
// didn't change anything that will affect network protocol.
// 003 = 0.97c2
// 004 = 0.97c3
// 005 = 0.97d-beta4
// 006 = 0.97d-beta4.2
// 007 = 0.97d-RC9
// [BB] Use the revision number to automatically make builds from
// different revisions incompatible. Skulltag only uses one byte
// to transfer NETGAMEVERSION, so we need to limit its value to [0,255].
#define NETGAMEVERSION (GetRevisionNumber() % 256)

// Version stored in the ini's [LastRun] section.
// Bump it if you made some configuration change that you want to
// be able to migrate in FGameConfigFile::DoGlobalSetup().
#define LASTRUNVERSION "211"

// [TP] Same as above except for Zandronum-specific changes
#define LASTZARUNVERSION "181"

// Protocol version used in demos.
// Bump it if you change existing DEM_ commands or add new ones.
// Otherwise, it should be safe to leave it alone.
// [rc4l] 0x21B, NOT upstream's 0x21A. Upstream bumped 0x219->0x21A for the un-truncated map name in
// demos (uzdoom@4acc04ce6); we were ALREADY at 0x21A for an unrelated reason of our own (the
// SoundActor pitch field below), so reusing their number would mean two different demo formats
// sharing one version and every existing 0x21A demo being read with the wrong map-name width.
// [Doruk-Aksoy] 0x21C: DEM_GIVECHEAT/DEM_TAKECHEAT amounts are longs (uzdoom@a2a1d214c0, which left the version alone).
#define DEMOGAMEVERSION 0x21C	// [rc4l] 0x21A: SoundActor pitch field; 0x21B: full-length map names in demos

// Minimum demo version we can play.
// Bump it whenever you change or remove existing DEM_ commands.
#define MINDEMOVERSION 0x215

// SAVEVER is the version of the information stored in level snapshots.
// Note that SAVEVER is not directly comparable to VERSION.
// SAVESIG should match SAVEVER.

// MINSAVEVER is the minimum level snapshot version that can be loaded.
// [rc4l] Raised from 3100: widening fixed_t to 64-bit doubled the on-disk width of every
// serialized fixed_t field, so no snapshot at or below LAST_FIXED32_SAVEVER can be decoded.
#define MINSAVEVER	4507

// [rc4l] The last SAVEVER whose level snapshots serialized fixed_t as 32 bits. fixed_t is now
// 64-bit (basictypes.h), so FArchive writes 8 bytes per fixed_t field instead of 4. SAVEVER and
// MINSAVEVER MUST both exceed this whenever fixed_t is wider than 32 bits, or old saves load
// misaligned and corrupt actor state. A static_assert in p_saveg.cpp enforces this.
#define LAST_FIXED32_SAVEVER 4506

// Use 4500 as the base git save version, since it's higher than the
// SVN revision ever got.
// [MGOOOOOO] 4508: AActor now serializes projectilepassradius (guarded in AActor::Serialize).
// [rc4l] 4509: AActor now serializes the MBF21 damage-group fields (Infighting/Projectile/Splash
// group), guarded in AActor::Serialize.
// [ZandroX] 4510: APlayerPawn now serializes FullHeight (guarded in APlayerPawn::Serialize).
// [MGOOOOOO] 4511: AActor now serializes flags9 and the ripper controls + runtime budget state
// (guarded in AActor::Serialize; see features/ripper).
// [rc4l] 4512: level_info_t / FLevelLocals sky, fade, F1, border and background name fields became
// FStrings and the sky pair became FTextureIDs (uzdoom@65e8563cf), so the serialised layout changed
// and older saves must not be read back into it.

// [rc4l] 4513: map names in level snapshots are stored as full strings rather than a fixed
// 8-character field (uzdoom@8ec95dc58). Upstream numbered the same change 4508; ours is a separate
// line that was already past that.
// [rc4l] 4514: AActor now serializes FriendPlayer (guarded in AActor::Serialize), so a saved
// friendly actor keeps the player it belongs to (uzdoom@e1130b860). Upstream numbered the same
// change 4509; ours is a separate line that was already past that.
// [rc4l] 4515: dmflags bit 19 changed meaning -- it was DF_RESPAWN_SUPER, it is now DF_YES_FREELOOK,
// and respawn-super moved to dmflags2 bit 27 (uzdoom@a21f01bc5). G_DoLoadGame migrates older saves.
// [rc4l] 4516: AActor now serializes weaponspecial, the weapon scratch counter split out of
// special1 (uzdoom@ee6e87d94). Upstream bumped for the same change; ours is a separate line.
// [rc4l] 4517: DACSThinker serializes its script list iteratively, longest-last, with an
// explicit count, instead of letting the archive chase the linked list recursively
// (uzdoom@e3640b5bf + 5170abfee). Upstream numbered the same change 4515; ours is a separate
// line that was already past that.
// [rc4l] 4518: each ACS module's data size is stored alongside its name, so a save made
// against a different build of the same-named BEHAVIOR is refused rather than loaded as
// garbage (uzdoom@3437f4fca + c494063eb). Upstream numbered it 4516; ours is a separate line.
// [rc4l] 4519: AActor serializes DamageMultiply, the outgoing-damage scale reachable from
// DECORATE and from ACS via APROP_DamageMultiplier (uzdoom@99b2cfa14 + e303833e5).
// [rc4l] 4520: AActor serializes TeleFogSourceType/TeleFogDestType, the per-actor teleport fog
// classes reachable from DECORATE and from ACS SetTeleFog/SwapTeleFog (uzdoom@30acb7200 cluster).
// [rc4l] 4521: AActor serializes mvFlags and APlayerPawn serializes MvType, the Quake movement
// model and its flag word (features/quake-movement). Numbered above upstream's 4520 rather than
// reusing the 4513 this branch was written against: saves made by builds 4514-4520 do not contain
// these fields, and a >= 4513 guard would have read them out of a file that never had them.
// [rc4l] 4523: uzdoom@3463b8787, MUSINFO state moved onto player_t.
// [rc4l] 4524: level snapshots hold DFlatDecal, features/decals' floor and ceiling marks, a class older
// builds do not know; from here a build refuses a save newer than its own (ComputeSaveVersionVerdict).
// [Doruk-Aksoy] 4525: the level snapshot's music holds the volume factor ACS SetMusicVolume set
// (uzdoom@da74b9df95, guarded in P_SerializeSounds). Upstream's keyed saves needed no bump.
// [Doruk-Aksoy] 4526: the level snapshot holds what the fua_ ACS functions turned its post-process shaders to
// (features/acs-shaders, guarded in SerializeLevelShaders).
// [Doruk-Aksoy] 4527: AActor serializes its GLDEFS fua_Material and the uniforms ACS set on it
// (features/actormaterials, guarded in SerializeActor).
// [rc4l] 4528: player_t's CurrentPlayerClass is an int rather than a byte (zandronum@9cee7e80ec24, which did not bump); older saves read it as a byte, guarded in player_t::Serialize.
// [rc4l] 4529: APlayerPawn serializes RejumpDelay (zandronum@f6f2e6ee1991123e36a712985f37df73bf1e1ace, which did not bump), guarded in APlayerPawn::Serialize.
// [rc4l] 4530: sectors no longer save their tag, which the tag manager rebuilds from the map (zandronum@a17262422dfc, its 4523); older saves skip it in P_SerializeWorld.
// [rc4l] 4531: lines no longer save their ID either (zandronum@020ebf903625, also its 4523); older saves skip it in P_SerializeWorld.
// [Doruk-Aksoy] 4532: ADynamicLight serializes a spot's inner and outer angles (features/dynlights, guarded in ADynamicLight::Serialize).
// [Doruk-Aksoy] 4533: AActor serializes its ACS handle slot (features/acs-handles, guarded in SerializeActor); the handle table rides in its own savegame chunk.
// [Doruk-Aksoy] 4538: flags7, flags8 and flags9 take UZDoom's bits and ours move to fua_flags (older saves remapped in AActor::Serialize), and BounceFlags is saved as 32 bits; 4534-4537 went unused.
// [Doruk-Aksoy] 4539: AActor serializes renderflags2, and an older save's LIGHTMULTALPHA moves into it from renderflags, whose bit is UZDoom's DONTFLIP (guarded in AActor::Serialize).
// [Doruk-Aksoy] 4540: each ACS script serializes its queries (features/acs-queries, guarded in SerializeScript); the next query id rides in its own savegame chunk.
// [Doruk-Aksoy] 4541: each ACS script serializes its tracers (features/acs-traces, guarded in SerializeScript).
// [Doruk-Aksoy] 4542: ACS tracers save their rules (features/acs-traces, guarded in SerializeScript).
// [Doruk-Aksoy] 4543: ACS tracers save their callback function (features/acs-traces, guarded in SerializeScript).
// [Doruk-Aksoy] 4544: AActor serializes its own APROP_FriendlySeeBlocks (features/acs-parity, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4545: player_t serializes a script's APROP_SoundClass (features/acs-parity, guarded in player_t::Serialize).
// [Doruk-Aksoy] 4546: each sector saves its planes' terrain by name (features/acs-parity, ACS SetSectorTerrain and the UDMF terrain keys, guarded in P_SerializeWorld).
// [Doruk-Aksoy] 4547: DEarthquake saves UZDoom's double fields, falloff, high point, roll, multipliers and damage (features/quake, older saves converted in DEarthquake::Serialize).
// [Doruk-Aksoy] 4548: DCeiling saves whether it slows when it crushes (features/line-specials, older saves take Zandronum's one-unit rule in DCeiling::Serialize).
// [Doruk-Aksoy] 4549: lines save their automap style (features/line-specials, Line_SetAutomapStyle and UDMF automapstyle, guarded in P_SerializeWorld).
// [Doruk-Aksoy] 4550: sectors save UZDoom's damage fields and players their hazard type and interval (features/sector-damage, older saves converted in P_SerializeWorld and player_t::Serialize).
// [Doruk-Aksoy] 4551: each sector plane saves its own glow colour and height (features/sector-glow, guarded in operator<< for sector_t::splane).
// [Doruk-Aksoy] 4552: sectors save their own fog density (features/fog-density, guarded in P_SerializeWorld).
// [Doruk-Aksoy] 4553: DFloor saves its reset height whole, where an int wrapped past 32768 units (features/line-specials, guarded in DFloor::Serialize).
// [Doruk-Aksoy] 4554: lines and sectors save their health and the level its health groups' (features/destructible, guarded in P_SerializeWorld).
// [Doruk-Aksoy] 4555: BasicArmor saves ActualSaveAmount and HUD messages and scripts their clip rectangle's aspect flag (guarded in their Serialize), UZDoom's.
// [Doruk-Aksoy] 4556: a DSDHacked frame no class owns saves as AActor plus its DeHackEd number past 1<<20, where nothing was written (features/mbf21, p_states.cpp).
// [Doruk-Aksoy] 4557: actors save their ThruBits (features/thru-bits, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4558: the status bar saves its top HudMessage layer (features/hudmsg-layers, guarded in DBaseStatusBar::Serialize).
// [Doruk-Aksoy] 4559 went unused: main took 4558 before the MBF21 groups and sector specials below merged.
// [Doruk-Aksoy] 4560: actors save their MBF21 groups as UZDoom stores them, 0 no group (features/mbf21, older saves converted in AActor::Serialize).
// [Doruk-Aksoy] 4561: sectors save their special as an int in UZDoom's numbers, MBF21's death and kill-monsters bits at 0x8000 and 0x10000 (features/sector-damage, older saves converted in P_SerializeWorld).
// [Doruk-Aksoy] 4562: actors save their DefThreshold, which A_SetChaseThreshold sets, and players a 16-bit WeaponState for WF_USER1OK-4 (features/decorate-uzdoom, guarded in AActor::Serialize and player_t::Serialize).
// [Doruk-Aksoy] 4563: flash faders save whether they clear their second colour when they end, as A_SetBlend's do (features/decorate-uzdoom, guarded in DFlashFader::Serialize).
// [Doruk-Aksoy] 4564: items from older saves take their class's new UZDoom item flags (NOTELEPORTFREEZE, NOSCREENBLINK, ISARMOR, ISHEALTH, ISKEYITEM), guarded in AInventory::Serialize.
// [Doruk-Aksoy] 4565: player pawns save the fields ACS may write that no save held, from ViewHeight to the Quake-movement tuning (features/acs-player-fields, in APlayerPawn::Serialize).
// [Doruk-Aksoy] 4566: actors save their A_SpriteOffset shift and their A_SetViewAngle, A_SetViewPitch and A_SetViewRoll angles (features/decorate-uzdoom, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4567: actors save their SpriteAngle and SpriteRotation (features/decorate-uzdoom, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4568: psprite layers save whether the player's own states made them, which keeps them past weapon changes (features/decorate-blocks, guarded in the pspdef_t serializer).
// [MGOOOOOO] 4569: actors save their burrow controls, what a running burrow shows, and the run itself (features/burrow, guarded in AActor::Serialize).
// [MGOOOOOO] 4570: actors save their stick, what it shows, how many are stuck to them and their StickHostAlpha (features/sticky, guarded in AActor::Serialize).
// [MGOOOOOO] 4571: actors save their fua_HitSides, the attack hitbox's side count (features/hitshape, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4572: actors save the values DECORATE last wrote to angle, pitch, roll, alpha and scale, which reads give back as written (features/decorate-uzdoom, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4573: actors save their SpawnTime, which GetAge and GetLevelSpawnTime count from (features/decorate-uzdoom, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4574: actors save the lights A_AttachLightDef and A_AttachLight gave them by id (features/attach-light, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4575: actors no longer save the fields their class holds for all of them, from SeeState to the ripper budgets (features/actor-layout, older saves read past in AActor::Serialize).
// [Doruk-Aksoy] 4576: actors save their VisibleAngles and VisiblePitch, which A_SetVisibleRotation changes (features/decorate-uzdoom, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4577: actors save what A_ChangeModel and the model flag actions changed of their models (features/change-model, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4578: actors save their bounce factors again, which a { } block writes per actor (features/decorate-blocks, guarded in AActor::Serialize).
// [Doruk-Aksoy] 4579: each ACS query saves its total, how many actors its last search matched before the cap (features/acs-queries, guarded in SerializeScript).
// [Doruk-Aksoy] 4580: the level saves everyone's view fog and each player's own (features/view-fog, guarded in SerializeLevelViewFog).
// [Doruk-Aksoy] 4581: a script's tracers save their size and their hits' offsets (features/acs-traces, kTracerSizeSaveVersion).
// [Doruk-Aksoy] 4582: a script saves what its last spawning call made, for fua_LastSpawned (features/actor-refs, kSpawnListSaveVersion).
// [Doruk-Aksoy] 4583: sectors save their portal slots and the level its portal tables, in place of skybox pointers and the default skybox (features/portals, kPortalTableSaveVersion).
// [Doruk-Aksoy] 4584: actors save their sub-tic carry, own timing and frame-set phases, and weapon layers theirs (features/subtic, kSubTicSaveVersion).
// [Doruk-Aksoy] 4585: a held actor saves its tics left, its pose and what it owes once released (features/actor-hold, kSaveVersion).
// [MGOOOOOO] 4586: sectors save the special a map reset gives back as an int, and the map's own fog density and glow (guarded in P_SerializeWorld).
// [Doruk-Aksoy] 4587: the level saves what scripts changed of its geometry (features/level-edit, kEditSaveVersion).
// [Doruk-Aksoy] 4588: and the pits scripts dug, with the map's own walls they reach (features/level-edit, kDigSaveVersion).
#define SAVEVER 4588


#define SAVEVERSTRINGIFY2(x) #x
#define SAVEVERSTRINGIFY(x) SAVEVERSTRINGIFY2(x)
#define SAVESIG "ZDOOMSAVE" SAVEVERSTRINGIFY(SAVEVER)

#define DYNLIGHT

// This is so that derivates can use the same savegame versions without worrying about engine compatibility
// [rc4l] Ours now. It is the engine string inside savegames (GetEngineString, g_game.cpp), so saves
// written by a build that still said ZANDRONUM will not load. Taken deliberately as part of the
// rebrand: this is a new foundation, not a Zandronum install with a different label.
#define GAMESIG "FORKUNDERA"
// [rc4l] The engine data pk3, named with this build's release key by src/zandronum/CMakeLists.txt so
// a stale one is not found rather than silently loaded. The fallback only exists for builds that
// bypass our CMake entirely.
#ifndef FUA_CORE_PK3_NAME
#define FUA_CORE_PK3_NAME "fua_core_dev.pk3"
#endif
#define BASEWAD FUA_CORE_PK3_NAME

// [rc4l] THE product display name. Every user-facing place that names this engine -- the console
// version line, the window/taskbar title -- reads this one macro, so a rebrand is a one-line edit
// here rather than a hunt through the tree.
//
// Still separate from GAMESIG / GAMENAME / GAMENAMELOWERCASE, which are not display names however
// much they read like them: GAMENAMELOWERCASE is the config FILENAME (m_specialpaths.cpp) and
// GAMESIG is the engine string inside savegames (GetEngineString, g_game.cpp). All three have now
// been moved to ForkUnderA anyway, which orphans existing settings and saves. That was a deliberate
// call, not a side effect: one clean break at the rebrand rather than carrying the old name forever.
// The separation stays because they answer different questions, and the next rename should not have
// to be a break as well.
#define FUA_NAME "Fua"

// [rc4l] What a server we start for the player is called by default, on the HOST form and in the
// browser. Built from FUA_NAME rather than spelled out, so the next rename is still one line.
#define FUA_DEFAULT_SERVERNAME	FUA_NAME " Server"

// More stuff that needs to be different for derivatives.
#define GAMENAME "ForkUnderA"
#define GAMENAMELOWERCASE "forkundera"
#define DOMAIN_NAME "zandronum.com"
#define FORUM_URL "https://" DOMAIN_NAME "/forum/"
#define BUGS_FORUM_URL	"https://" DOMAIN_NAME "/tracker/"
#define WIKI_URL "https://wiki." DOMAIN_NAME "/"

// [rc4l] Where a player is sent when their BUILD does not match a server's.
//
// Deliberately not DOMAIN_NAME. A protocol mismatch against a ZandroX server is a ZandroX build
// mismatch, and zandronum.com has nothing to offer that player -- it does not publish the build they
// are being told to go and find. The other DOMAIN_NAME uses are Zandronum's own services (the
// buy-Doom and Freedoom redirects) and stay where they are.
#define FUA_RELEASES_URL "https://github.com/rc4l/ForkUnderA/releases"

// [BC] This is what's displayed as the title for server windows.
#define	SERVERCONSOLE_TITLESTRING	GAMENAME " v" DOTVERSIONSTR " Server"

#if defined(__APPLE__) || defined(_WIN32)
#define GAME_DIR GAMENAME
#else
#define GAME_DIR ".config/" GAMENAMELOWERCASE
#endif


// The maximum length of one save game description for the menus.
#define SAVESTRINGSIZE		24

#endif //__VERSION_H__
