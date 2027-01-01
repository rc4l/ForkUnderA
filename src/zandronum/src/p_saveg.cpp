/*
** p_saveg.cpp
** Code for serializing the world state in an archive
**
**---------------------------------------------------------------------------
** Copyright 1998-2006 Randy Heit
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

#include "i_system.h"
#include "p_local.h"

// State.
#include "dobject.h"
#include "doomstat.h"
#include "r_state.h"
#include "m_random.h"
#include "p_saveg.h"
#include "s_sndseq.h"
#include "v_palette.h"
#include "a_sharedglobal.h"
#include "r_data/r_interpolate.h"
#include "g_level.h"
#include "po_man.h"
#include "p_setup.h"
#include "r_data/colormaps.h"
#include "farchive.h"
#include "p_lnspec.h"
#include "p_acs.h"
// [BB] New #includes.
#include "deathmatch.h"
#include "cl_demo.h"
#include "network.h"
#include "version.h"
#include "p_terrain.h"
#include "features/destructible/destructible.h"	// [Doruk-Aksoy] SerializeGroups
#include "features/net-session/netrole.h"   // [Doruk-Aksoy] zx::net::IsServer
#include "features/gamecopy/gamecopy.h"   // [Doruk-Aksoy] NoteMapLoaded
#include "features/sticky/sticky.h"	// [MGOOOOOO] AllLoaded
#include "features/sector-damage/computation/sectordamage_compute.h"	// [Doruk-Aksoy] the old buckets
#include "features/portals/portals.h"

// [rc4l] fixed_t has no dedicated FArchive overload, so `arc << <fixed_t>` binds to the QWORD
// operator and writes 8 bytes now that fixed_t is 64-bit -- level snapshots serialize every
// fixed_t field (actor x/y/z, scale, floorz, plane coeffs, ...) at double the old width. That
// silently changed the on-disk format, so the version must move past the last 32-bit format or
// old saves load misaligned. This fires at compile time if fixed_t is widened without the bump.
static_assert(sizeof(fixed_t) == 4 || SAVEVER > LAST_FIXED32_SAVEVER,
	"fixed_t is wider than 32 bits but SAVEVER was not advanced past the last 32-bit save format");
static_assert(sizeof(fixed_t) == 4 || MINSAVEVER > LAST_FIXED32_SAVEVER,
	"fixed_t is wider than 32 bits but MINSAVEVER still accepts 32-bit-format snapshots");

static void CopyPlayer (player_t *dst, player_t *src, const char *name);
static void ReadOnePlayer (FArchive &arc, bool skipload);
static void ReadMultiplePlayers (FArchive &arc, int numPlayers, int numPlayersNow, bool skipload);
static void SpawnExtraPlayers ();

inline FArchive &operator<< (FArchive &arc, FLinkedSector &link)
{
	arc << link.Sector << link.Type;
	return arc;
}

//
// P_ArchivePlayers
//
void P_SerializePlayers (FArchive &arc, bool skipload)
{
	BYTE numPlayers, numPlayersNow;
	int i;

	// Count the number of players present right now.
	for (numPlayersNow = 0, i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i])
		{
			++numPlayersNow;
		}
	}

	if (arc.IsStoring())
	{
		// Record the number of players in this save.
		arc << numPlayersNow;

		// Record each player's name, followed by their data.
		for (i = 0; i < MAXPLAYERS; ++i)
		{
			if (playeringame[i])
			{
				arc.WriteString (players[i].userinfo.GetName());
				players[i].Serialize (arc);
			}
		}
	}
	else
	{
		arc << numPlayers;

		// If there is only one player in the game, they go to the
		// first player present, no matter what their name.
		if (numPlayers == 1)
		{
			ReadOnePlayer (arc, skipload);
		}
		else
		{
			ReadMultiplePlayers (arc, numPlayers, numPlayersNow, skipload);
		}
		if (!skipload && numPlayersNow > numPlayers)
		{
			SpawnExtraPlayers ();
		}
		// Redo pitch limits, since the spawned player has them at 0.
		players[consoleplayer].SendPitchLimits();

		// [AK] Stuff to do if the local player was spectating.
		if (players[consoleplayer].bSpectating)
		{
			// [AK] If they're a dead spectator, make them a true spectator.
			if (players[consoleplayer].bDeadSpectator)
				PLAYER_SetSpectator (&players[consoleplayer], false, false);

			// [AK] Set the NOCLIP flag/cheats depending on whether or not
			// there should be no physical restrictions.
			if (players[consoleplayer].mo != nullptr)
			{
				if (P_IsSpectatorUnrestricted (players[consoleplayer].mo))
				{
					players[consoleplayer].mo->flags |= MF_NOCLIP;
	// [rc4l] uzdoom@337682934 moved the fly state from player_t::cheats to the actor's flags7, and
	// nothing reads CF_FLY any more. This is a Zandronum call site upstream has no equivalent of, so
	// it has to be carried across by hand or flight is silently lost here.
					players[consoleplayer].cheats |= (CF_NOCLIP | CF_NOCLIP2);
					players[consoleplayer].mo->flags7 |= MF7_FLYCHEAT;
				}
				else
				{
					players[consoleplayer].mo->flags &= ~MF_NOCLIP;
					players[consoleplayer].cheats &= ~(CF_NOCLIP | CF_NOCLIP2);
				}
			}
		}
	}
}

static void ReadOnePlayer (FArchive &arc, bool skipload)
{
	int i;
	char *name = NULL;
	bool didIt = false;

	arc << name;

	for (i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i])
		{
			if (!didIt)
			{
				didIt = true;
				player_t playerTemp;
				playerTemp.Serialize (arc);
				if (!skipload)
				{
					CopyPlayer (&players[i], &playerTemp, name);
				}
			}
			else
			{
				if (players[i].mo != NULL)
				{
					players[i].mo->Destroy();
					players[i].mo = NULL;
				}
			}
		}
	}
	delete[] name;
}

static void ReadMultiplePlayers (FArchive &arc, int numPlayers, int numPlayersNow, bool skipload)
{
	// For two or more players, read each player into a temporary array.
	int i, j;
	char **nametemp = new char *[numPlayers];
	player_t *playertemp = new player_t[numPlayers];
	BYTE *tempPlayerUsed = new BYTE[numPlayers];
	BYTE playerUsed[MAXPLAYERS];

	for (i = 0; i < numPlayers; ++i)
	{
		nametemp[i] = NULL;
		arc << nametemp[i];
		playertemp[i].Serialize (arc);
		tempPlayerUsed[i] = 0;
	}
	for (i = 0; i < MAXPLAYERS; ++i)
	{
		playerUsed[i] = playeringame[i] ? 0 : 2;
	}

	if (!skipload)
	{
		// Now try to match players from the savegame with players present
		// based on their names. If two players in the savegame have the
		// same name, then they are assigned to players in the current game
		// on a first-come, first-served basis.
		for (i = 0; i < numPlayers; ++i)
		{
			for (j = 0; j < MAXPLAYERS; ++j)
			{
				if (playerUsed[j] == 0 && stricmp(players[j].userinfo.GetName(), nametemp[i]) == 0)
				{ // Found a match, so copy our temp player to the real player
					Printf ("Found player %d (%s) at %d\n", i, nametemp[i], j);
					CopyPlayer (&players[j], &playertemp[i], nametemp[i]);
					playerUsed[j] = 1;
					tempPlayerUsed[i] = 1;
					break;
				}
			}
		}

		// Any players that didn't have matching names are assigned to existing
		// players on a first-come, first-served basis.
		for (i = 0; i < numPlayers; ++i)
		{
			if (tempPlayerUsed[i] == 0)
			{
				for (j = 0; j < MAXPLAYERS; ++j)
				{
					if (playerUsed[j] == 0)
					{
						Printf ("Assigned player %d (%s) to %d (%s)\n", i, nametemp[i], j, players[j].userinfo.GetName());
						CopyPlayer (&players[j], &playertemp[i], nametemp[i]);
						playerUsed[j] = 1;
						tempPlayerUsed[i] = 1;
						break;
					}
				}
			}
		}

		// Make sure any extra players don't have actors spawned yet. Happens if the players
		// present now got the same slots as they had in the save, but there are not as many
		// as there were in the save.
		for (j = 0; j < MAXPLAYERS; ++j)
		{
			if (playerUsed[j] == 0)
			{
				if (players[j].mo != NULL)
				{
					players[j].mo->Destroy();
					players[j].mo = NULL;
				}
			}
		}

		// Remove any temp players that were not used. Happens if there are fewer players
		// than there were in the save, and they got shuffled.
		for (i = 0; i < numPlayers; ++i)
		{
			if (tempPlayerUsed[i] == 0)
			{
				playertemp[i].mo->Destroy();
				playertemp[i].mo = NULL;
			}
		}
	}

	delete[] tempPlayerUsed;
	delete[] playertemp;
	for (i = 0; i < numPlayers; ++i)
	{
		delete[] nametemp[i];
	}
	delete[] nametemp;
}

static void CopyPlayer (player_t *dst, player_t *src, const char *name)
{
	// The userinfo needs to be saved for real players, but it
	// needs to come from the save for bots.
	userinfo_t uibackup;
	userinfo_t uibackup2;

	uibackup.TransferFrom(dst->userinfo);
	uibackup2.TransferFrom(src->userinfo);

	int chasecam = dst->cheats & CF_CHASECAM;	// Remember the chasecam setting
	bool attackdown = dst->attackdown;
	bool usedown = dst->usedown;

	
	*dst = *src;		// To avoid memory leaks at this point the userinfo in src must be empty which is taken care of by the TransferFrom call above.

	dst->cheats |= chasecam;

	/* [BB] Zandronum treats bots differently.
	if (dst->isbot)
	{
		botinfo_t *thebot = bglobal.botinfo;
		while (thebot && stricmp (name, thebot->name))
		{
			thebot = thebot->next;
		}
		if (thebot)
		{
			thebot->inuse = true;
		}
		bglobal.botnum++;
		bglobal.botingame[dst - players] = true;
		dst->userinfo.TransferFrom(uibackup2);
	}
	else
	*/
	{
		dst->userinfo.TransferFrom(uibackup);
	}
	// Validate the skin
	dst->userinfo.SkinNumChanged(R_FindSkin(skins[dst->userinfo.GetSkin()].name, dst->CurrentPlayerClass));

	// Make sure the player pawn points to the proper player struct.
	if (dst->mo != NULL)
	{
		dst->mo->player = dst;
	}
	// These 2 variables may not be overwritten.
	dst->attackdown = attackdown;
	dst->usedown = usedown;
}

static void SpawnExtraPlayers ()
{
	// If there are more players now than there were in the savegame,
	// be sure to spawn the extra players.
	int i;

	if (deathmatch)
	{
		return;
	}

	for (i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i] && players[i].mo == NULL)
		{
			players[i].playerstate = PST_ENTER;
			P_SpawnPlayer(&playerstarts[i], i, (level.flags2 & LEVEL2_PRERAISEWEAPON) ? SPF_WEAPONFULLYUP : 0);
		}
	}
}

// [Doruk-Aksoy] A plane's terrain by its TERRAIN name, since another load's lumps may number them otherwise; -1, the flat's own, saves as no name.
static void SerializeTerrain (FArchive &arc, int &terrain)
{
	FName name = terrain >= 0 && terrain < (int)Terrains.Size() ? Terrains[terrain].Name : FName(NAME_None);
	arc << name;
	if (arc.IsLoading())
		terrain = P_FindTerrain(name);
}

//
// P_ArchiveWorld
//
// [Doruk-Aksoy] features/sector-damage: UZDoom's fields from 4550 on; before, a damage and a means of death, read in Sector_SetDamage's old buckets.
static void SerializeSectorDamage (FArchive &arc, sectordamage_t &d)
{
	if (SaveVersion >= 4550)
	{
		arc << d.amount << d.type << d.interval << d.leak << d.flags;
		return;
	}
	short damage, mod;
	arc << damage << mod;
	const zx::sectordamage::Buckets buckets = zx::sectordamage::ComputeLegacyBuckets (damage);
	d.amount = damage;
	d.type = MODtoDamageType (mod);
	d.interval = (short)buckets.interval;
	d.leak = (short)buckets.leak;
	d.flags = 0;
}

void P_SerializeWorld (FArchive &arc)
{
	int i, j;
	sector_t *sec;
	line_t *li;
	zone_t *zn;

	// [BC] In client mode, just archive whether or not the line's been seen.
	if ( NETWORK_InClientMode() )
	{
		// do lines
		for (i = 0, li = lines; i < numlines; i++, li++)
		{
			arc << li->flags;
		}

		return;
	}

	// do sectors
	for (i = 0, sec = sectors; i < numsectors; i++, sec++)
	{
		arc << sec->floorplane
			<< sec->ceilingplane;
		arc << sec->lightlevel;
		if (arc.IsLoading() && SaveVersion < 4561)
		{
			// [Doruk-Aksoy] A short in the old numbers, MBF21's bits at 0x2000 and 0x4000.
			short special;
			arc << special;
			sec->special = zx::sectordamage::ComputeSavedSectorSpecial (special);
		}
		else
			arc << sec->special;
		// [rc4l] Ported from zandronum@a17262422dfc, whose 4523 is our 4530: tags live in the tag manager now, rebuilt from the map.
		if (SaveVersion < 4530)
		{
			short tag;
			arc << tag;
		}
		arc	<< sec->soundtraversed
			<< sec->seqType
			<< sec->friction
			<< sec->movefactor
			<< sec->floordata
			<< sec->ceilingdata
			<< sec->lightingdata
			<< sec->stairlock
			<< sec->prevsec
			<< sec->nextsec
			<< sec->planes[sector_t::floor]
			<< sec->planes[sector_t::ceiling]
			<< sec->heightsec
			<< sec->bottommap << sec->midmap << sec->topmap
			<< sec->gravity;
		SerializeSectorDamage (arc, sec->damage);
		arc << sec->SoundTarget
			<< sec->SecActTarget
			<< sec->sky
			<< sec->MoreFlags
			<< sec->Flags;
		// [Doruk-Aksoy] features/portals: each plane's portal slot, where an old save had its own skybox pointers.
		if (SaveVersion >= kPortalTableSaveVersion)
			arc << sec->Portals[sector_t::floor] << sec->Portals[sector_t::ceiling];
		else
		{
			TObjPtr<ASkyViewpoint> floorBox, ceilingBox;
			arc << floorBox << ceilingBox;
			P_TakeLegacySkyboxes(sec, floorBox, ceilingBox);
		}
		arc << sec->ZoneNumber
			<< sec->secretsector
			<< sec->interpolations[0]
			<< sec->interpolations[1]
			<< sec->interpolations[2]
			<< sec->interpolations[3]
			<< sec->SeqName;

		sec->e->Serialize(arc);
		if (arc.IsStoring ())
		{
			arc << sec->ColorMap->Color
				<< sec->ColorMap->Fade;
			BYTE sat = sec->ColorMap->Desaturate;
			arc << sat;
		}
		else
		{
			PalEntry color, fade;
			BYTE desaturate;
			arc << color << fade
				<< desaturate;
			sec->ColorMap = GetSpecialLights (color, fade, desaturate);
		}
		// [Doruk-Aksoy] features/fog-density: the sector's own fog density from 4552 on, none before.
		if (SaveVersion >= 4552)
			arc << sec->FogDensity;
		else
			sec->FogDensity = 0;
		// [Doruk-Aksoy] features/destructible: each part's health from 4554 on; before, the map's, kept from its load.
		if (SaveVersion >= 4554)
			arc << sec->healthfloor << sec->healthceiling << sec->health3d;
		// begin of GZDoom additions
		arc << sec->reflect[sector_t::ceiling] << sec->reflect[sector_t::floor];
		// end of GZDoom additions

		// [BC]
		arc << sec->floorOrCeiling
			<< sec->bCeilingHeightChange
			<< sec->bFloorHeightChange
			<< sec->SavedCeilingPlane
			<< sec->SavedFloorPlane
			<< sec->SavedCeilingTexZ
			<< sec->SavedFloorTexZ
			<< sec->bFlatChange
			<< sec->SavedFloorPic
			<< sec->SavedCeilingPic
			<< sec->bLightChange
			<< sec->SavedLightLevel;
		if (arc.IsStoring ())
		{
			arc << sec->SavedColorMap->Color
				<< sec->SavedColorMap->Fade;
			BYTE sat = sec->SavedColorMap->Desaturate;
			arc << sat;
		}
		else
		{
			PalEntry color, fade;
			BYTE desaturate;
			arc << color << fade
				<< desaturate;
			sec->SavedColorMap = GetSpecialLights (color, fade, desaturate);
		}
		arc << sec->SavedGravity
			<< sec->SavedFloorXOffset
			<< sec->SavedFloorYOffset
			<< sec->SavedCeilingXOffset
			<< sec->SavedCeilingYOffset
			<< sec->SavedFloorXScale
			<< sec->SavedFloorYScale
			<< sec->SavedCeilingXScale
			<< sec->SavedCeilingYScale
			<< sec->SavedFloorAngle
			<< sec->SavedCeilingAngle
			<< sec->SavedBaseFloorAngle
			<< sec->SavedBaseFloorYOffset
			<< sec->SavedBaseCeilingAngle
			<< sec->SavedBaseCeilingYOffset
			<< sec->SavedFriction
			<< sec->SavedMoveFactor;
		if (arc.IsLoading() && SaveVersion < 4586)
		{
			// [MGOOOOOO] A short, in the old numbers before 4561.
			short special;
			arc << special;
			sec->SavedSpecial = SaveVersion < 4561 ? zx::sectordamage::ComputeSavedSectorSpecial (special) : special;
		}
		else
			arc << sec->SavedSpecial;
		SerializeSectorDamage (arc, sec->SavedDamage);
		arc << sec->SavedCeilingReflect
			<< sec->SavedFloorReflect;
		// [Doruk-Aksoy] features/acs-parity: each plane's own terrain and the map's, by name from 4546 on, as UZDoom saves them.
		for (int pos = sector_t::floor; pos <= sector_t::ceiling; pos++)
		{
			if (SaveVersion >= 4546)
			{
				SerializeTerrain(arc, sec->terrainnum[pos]);
				SerializeTerrain(arc, sec->SavedTerrainnum[pos]);
			}
			else
				sec->terrainnum[pos] = sec->SavedTerrainnum[pos] = -1;
		}
		// [MGOOOOOO] The map's own fog density and glow, which a map reset gives back, from 4586 on; before, as the map's load left them.
		if (SaveVersion >= 4586)
		{
			arc << sec->SavedFogDensity;
			for (int pos = sector_t::floor; pos <= sector_t::ceiling; pos++)
				arc << sec->SavedGlowColor[pos] << sec->SavedGlowHeight[pos];
		}
	}

	// do lines
	for (i = 0, li = lines; i < numlines; i++, li++)
	{
		arc << li->flags
			<< li->activation
			<< li->special
			<< li->Alpha;

		// [rc4l] Ported from zandronum@020ebf903625, whose 4523 is our 4531: line IDs live in the tag manager now, rebuilt from the map.
		if (SaveVersion < 4531)
		{
			int id;
			arc << id;
		}
		if (P_IsACSSpecial(li->special))
		{
			P_SerializeACSScriptNumber(arc, li->args[0], false);
		}
		else
		{
			arc << li->args[0];
		}
		arc << li->args[1] << li->args[2] << li->args[3] << li->args[4];
		// [BC]
		arc << li->TexChangeFlags
			<< li->SavedSpecial
			<< li->SavedArgs[0] << li->SavedArgs[1] << li->SavedArgs[2] << li->SavedArgs[3] << li->SavedArgs[4]
			<< li->SavedFlags
			<< li->SavedAlpha;

		// [Doruk-Aksoy] features/line-specials: a line's automap style, none before.
		if (SaveVersion >= 4549)
			arc << li->automapstyle;
		else
			li->automapstyle = 0;
		// [Doruk-Aksoy] features/destructible: the line's health from 4554 on; before, the map's.
		if (SaveVersion >= 4554)
			arc << li->health;
		// [Doruk-Aksoy] features/portals: the line's portal and wall copy, which the map's load would otherwise leave as a fresh start had them.
		if (SaveVersion >= kPortalTableSaveVersion)
			arc << li->portalindex << li->portaltransferred;

		for (j = 0; j < 2; j++)
		{
			if (li->sidedef[j] == NULL)
				continue;

			side_t *si = li->sidedef[j];
			arc << si->textures[side_t::top]
				<< si->textures[side_t::mid]
				<< si->textures[side_t::bottom]
				<< si->Light
				<< si->Flags
				<< si->LeftSide
				<< si->RightSide
				<< si->Index;
			DBaseDecal::SerializeChain (arc, &si->AttachedDecals);
			// [BC]
			arc << si->SavedFlags;
		}
	}

	// do zones
	arc << numzones;

	if (arc.IsLoading())
	{
		if (zones != NULL)
		{
			delete[] zones;
		}
		zones = new zone_t[numzones];
	}

	for (i = 0, zn = zones; i < numzones; ++i, ++zn)
	{
		arc << zn->Environment;
	}

	// [Doruk-Aksoy] features/destructible: each health group's own health, from 4554 on.
	if (SaveVersion >= 4554)
		zx::destructible::SerializeGroups (arc);

	// [Doruk-Aksoy] features/portals: the tables, from 4583 on; an older save keeps the map's, its sectors' skyboxes taken above.
	if (SaveVersion >= kPortalTableSaveVersion)
		P_SerializePortals (arc);

	// [Doruk-Aksoy] A save or a hub return wrote the sides and their decals directly, so the render copy's next scan compares them all.
	if (arc.IsLoading())
		zx::gamecopy::NoteMapLoaded();
}

void extsector_t::Serialize(FArchive &arc)
{
	arc << FakeFloor.Sectors
		<< Midtex.Floor.AttachedLines 
		<< Midtex.Floor.AttachedSectors
		<< Midtex.Ceiling.AttachedLines
		<< Midtex.Ceiling.AttachedSectors
		<< Linked.Floor.Sectors
		<< Linked.Ceiling.Sectors

		// [Dusk] Store the move distance too
		<< Midtex.Floor.MoveDistance
		<< Midtex.Ceiling.MoveDistance;
}

FArchive &operator<< (FArchive &arc, side_t::part &p)
{
	arc << p.xoffset << p.yoffset << p.interpolation << p.texture 
		<< p.xscale << p.yscale 

		// [AK] Store the saved offsets, scale, and texture too.
		<< p.SavedXOffset << p.SavedYOffset
		<< p.SavedTexture << p.SavedXScale << p.SavedYScale; // << p.Light;
	return arc;
}

FArchive &operator<< (FArchive &arc, sector_t::splane &p)
{
	arc << p.xform.xoffs << p.xform.yoffs << p.xform.xscale << p.xform.yscale 
		<< p.xform.angle << p.xform.base_yoffs << p.xform.base_angle
		<< p.Flags << p.Light << p.Texture << p.TexZ << p.alpha;
	// [Doruk-Aksoy] features/sector-glow: a plane's own glow from 4551 on, none before.
	if (SaveVersion >= 4551)
		arc << p.GlowColor << p.GlowHeight;
	else
	{
		p.GlowColor = 0;
		p.GlowHeight = 0;
	}
	return arc;
}


//
// Thinkers
//

//
// P_ArchiveThinkers
//

void P_SerializeThinkers (FArchive &arc, bool hubLoad)
{
	DImpactDecal::SerializeTime (arc);
	DThinker::SerializeAll (arc, hubLoad);
	// [MGOOOOOO] features/sticky: every host is back at the height it was saved at.
	if (arc.IsLoading ())
		zx::sticky::AllLoaded ();
}

//==========================================================================
//
// ArchiveSounds
//
//==========================================================================

void P_SerializeSounds (FArchive &arc)
{
	S_SerializeSounds (arc);
	DSeqNode::SerializeSequences (arc);
	char *name = NULL;
	BYTE order;

	if (arc.IsStoring ())
	{
		order = S_GetMusic (&name);
	}
	arc << name << order;
	// [Doruk-Aksoy] uzdoom@da74b9df95: the music volume ACS set, which saves before 4525 do not hold (they keep the level's 1).
	float musvol = level.MusicVolume;
	if (SaveVersion >= 4525)
		arc << musvol;
	if (arc.IsLoading ())
	{
		// [BB] Save the music change.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVER_SetMapMusic( name, order );

		if (!S_ChangeMusic (name, order))
			if (level.cdtrack == 0 || !S_ChangeCDMusic (level.cdtrack, level.cdid))
				S_ChangeMusic (level.Music, level.musicorder);
		level.SetMusicVolume (musvol);
		// [Doruk-Aksoy] A loaded factor applies to the song it restarted, so clients joining hear it too.
		if ( zx::net::IsServer( ))
			SERVER_SetMapMusicVolume( musvol );
	}
	delete[] name;
}

//==========================================================================
//
// ArchivePolyobjs
//
//==========================================================================
#define ASEG_POLYOBJS	104

void P_SerializePolyobjs (FArchive &arc)
{
	int i;
	FPolyObj *po;

	if (arc.IsStoring ())
	{
		int seg = ASEG_POLYOBJS;
		arc << seg << po_NumPolyobjs;
		for(i = 0, po = polyobjs; i < po_NumPolyobjs; i++, po++)
		{
			arc << po->tag << po->angle << po->StartSpot.x <<
				po->StartSpot.y << po->interpolation;
  		}
	}
	else
	{
		int data;
		angle_t angle;
		fixed_t deltaX, deltaY;

		arc << data;
		if (data != ASEG_POLYOBJS)
			I_Error ("Polyobject marker missing");

		arc << data;
		if (data != po_NumPolyobjs)
		{
			I_Error ("UnarchivePolyobjs: Bad polyobj count");
		}
		for (i = 0, po = polyobjs; i < po_NumPolyobjs; i++, po++)
		{
			arc << data;
			if (data != po->tag)
			{
				I_Error ("UnarchivePolyobjs: Invalid polyobj tag");
			}
			arc << angle;
			po->RotatePolyobj (angle, true);	// [rc4l] uzdoom@6fd70ff32: fromsave -- do not damage or be blocked
			arc << deltaX << deltaY << po->interpolation;
			deltaX -= po->StartSpot.x;
			deltaY -= po->StartSpot.y;
			po->MovePolyobj ((int)(deltaX), (int)(deltaY), true);
		}
	}
}

//==========================================================================
//
// RecalculateDrawnSubsectors
//
// In case the subsector data is unusable this function tries to reconstruct
// if from the linedefs' ML_MAPPED info.
//
//==========================================================================

void RecalculateDrawnSubsectors()
{
	for(int i=0;i<numsubsectors;i++)
	{
		subsector_t *sub = &subsectors[i];
		for(unsigned int j=0;j<sub->numlines;j++)
		{
			if (sub->firstline[j].linedef != NULL && 
				(sub->firstline[j].linedef->flags & ML_MAPPED))
			{
				sub->flags |= SSECF_DRAWN;
			}
		}
	}
}

//==========================================================================
//
// ArchiveSubsectors
//
//==========================================================================

void P_SerializeSubsectors(FArchive &arc)
{
	int num_verts, num_subs, num_nodes;	
	BYTE by;

	if (arc.IsStoring())
	{
		if (hasglnodes)
		{
			arc << numvertexes << numsubsectors << numnodes;	// These are only for verification
			for(int i=0;i<numsubsectors;i+=8)
			{
				by = 0;
				for(int j=0;j<8;j++)
				{
					if (i+j<numsubsectors && (subsectors[i+j].flags & SSECF_DRAWN))
					{
						by |= (1<<j);
					}
				}
				arc << by;
			}
		}
		else
		{
			int v = 0;
			arc << v << v << v;
		}
	}
	else
	{
		arc << num_verts << num_subs << num_nodes;
		if (num_verts != numvertexes ||
			num_subs != numsubsectors ||
			num_nodes != numnodes)
		{
			// Nodes don't match - we can't use this info
			for(int i=0;i<num_subs;i+=8)
			{
				// Skip the subsector info.
				arc << by;
			}
			if (hasglnodes)
			{
				RecalculateDrawnSubsectors();
			}
			return;
		}
		else
		{
			for(int i=0;i<numsubsectors;i+=8)
			{
				arc << by;
				for(int j=0;j<8;j++)
				{
					if ((by & (1<<j)) && i+j<numsubsectors)
					{
						subsectors[i+j].flags |= SSECF_DRAWN;
					}
				}
			}
		}
	}
}
