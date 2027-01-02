//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1998-1998 Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2016 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//		Teleportation.
//
//-----------------------------------------------------------------------------


#include "templates.h"
#include "doomtype.h"
#include "doomdef.h"
#include "s_sound.h"
#include "p_local.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] the arrival fog through an interactive portal
#include "cl_main.h"	// [rc4l] CLIENT_PREDICT_IsPredicting
#include "p_terrain.h"
#include "r_state.h"
#include "gi.h"
#include "a_sharedglobal.h"
#include "m_random.h"
#include "i_system.h"
#include "doomstat.h"
// [BB] New #includes.
#include "sv_commands.h"
#include "network.h"
#include "features/net-snapshot/capture.h"	// [Kaori-Chani] ClientEffect
#include "features/net-snapshot/ghostactor.h"	// [Kaori-Chani] FirstStandingMirrorIn
#include "features/teleport-dests/teleportdests.h"	// [Doruk-Aksoy] the level's teleport exits
#include "d_player.h"
#include "a_artifacts.h"
#include "features/decorate-uzdoom/computation/itemflags_compute.h"
#include "features/actor-refs/actorrefs.h"	// [Doruk-Aksoy] TidMatch
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] reversed gravity

#define FUDGEFACTOR		10

// [Doruk-Aksoy] The tics a teleport freezes a player for, as UZDoom's PlayerPawn.GetTeleportFreezeTime.
static int TeleportFreezeTics(AActor *thing)
{
	bool noFreeze = false;
	for (AInventory *item = thing->Inventory; item != NULL && !noFreeze; item = item->Inventory)
		noFreeze = item->IsKindOf(RUNTIME_CLASS(APowerup)) && (item->ItemFlags & IF_NOTELEPORTFREEZE);
	// [Doruk-Aksoy] A class's defaults are no constructed object, so the live actor answers IsKindOf.
	const int freezeTime = thing->IsKindOf(RUNTIME_CLASS(APlayerPawn)) ? static_cast<const APlayerPawn *>(thing->GetDefault())->TeleportFreezeTime : 18;
	return zx::decorateuzdoom::ComputeTeleportFreezeTics(freezeTime, noFreeze);
}

static FRandom pr_teleport ("Teleport");

extern void P_CalcHeight (player_t *player);

CVAR (Bool, telezoom, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG);

IMPLEMENT_CLASS (ATeleportFog)

void ATeleportFog::PostBeginPlay ()
{
	Super::PostBeginPlay ();
	S_Sound (this, CHAN_BODY, "misc/teleport", 1, ATTN_NORM);
	switch (gameinfo.gametype)
	{
	case GAME_Hexen:
	case GAME_Heretic:
		SetState(FindState(NAME_Raven));
		break;

	case GAME_Strife:
		SetState(FindState(NAME_Strife));
		break;
		
	default:
		break;
	}
}

//==========================================================================
//
// P_SpawnTeleportFog
//
// The beginning of customizable teleport fog
// (not active yet)
//
//==========================================================================

// [rc4l] uzdoom@30acb7200 through 2747f9a9f, taken as one settled form. The fog an actor leaves
// behind and the fog it arrives in are now its own properties, and either may be NULL to mean
// "spawn nothing" (uzdoom@dcab57b23 -- the earlier versions could not express that).
// [rc4l] returns the fog it spawned, which upstream has no need for -- we do, because the server
// has to tell clients about anything it spawns and the call sites are the ones holding that duty.
AActor *P_SpawnTeleportFog(AActor *mobj, fixed_t x, fixed_t y, fixed_t z, bool beforeTele, bool setTarget)
{
	AActor *mo = NULL;
	const PClass *fog = beforeTele ? mobj->Ext().TeleFogSourceType : mobj->Ext().TeleFogDestType;

	// [Doruk-Aksoy] No SeeSound, as uzdoom@30acb7200 dropped it: TeleportFog's PostBeginPlay cut it offline, while a level 3 client heard it.
	if (fog != NULL)
		mo = Spawn(fog, x, y, z, ALLOW_REPLACE);

	if (mo != NULL && setTarget)
		mo->target = mobj;

	return mo;
}

//
// TELEPORTATION
//

bool P_Teleport (AActor *thing, fixed_t x, fixed_t y, fixed_t z, angle_t angle,
				 bool useFog, bool sourceFog, bool keepOrientation, bool bHaltVelocity, bool keepHeight)
{
	fixed_t oldx;
	fixed_t oldy;
	fixed_t oldz;
	fixed_t aboveFloor;
	player_t *player;
	angle_t an;
	sector_t *destsect;
	bool resetpitch = false;
	fixed_t floorheight, ceilingheight;
	fixed_t missilespeed;

	oldx = thing->x;
	oldy = thing->y;
	oldz = thing->z;
	// [MGOOOOOO] features/reverse-gravity: how far it is off its ground, and so where it arrives, measured from the ceiling when reversed.
	const bool rev = zx::reversegravity::Reversed (thing);
	aboveFloor = zx::reversegravity::GroundGap (rev, thing);
	destsect = P_PointInSector (x, y);
	// killough 5/12/98: exclude voodoo dolls:
	player = thing->player;
	if (player && player->mo != thing)
		player = NULL;
	floorheight = destsect->floorplane.ZatPoint (x, y);
	ceilingheight = destsect->ceilingplane.ZatPoint (x, y);
	const fixed_t groundheight = zx::reversegravity::RestZ (rev, thing, floorheight, ceilingheight);
	if (thing->flags & MF_MISSILE)
	{ // We don't measure z velocity, because it doesn't change.
		missilespeed = xs_CRoundToInt(TVector2<double>((double)(thing->velx),(double)( thing->vely)).Length());
	}
	if (keepHeight)
	{
		z = groundheight + zx::reversegravity::GroundVelZ (rev, aboveFloor);
	}
	else if (z == ONFLOORZ)
	{
		if (player)
		{
			if (thing->flags & MF_NOGRAVITY && aboveFloor)
			{
				z = groundheight + zx::reversegravity::GroundVelZ (rev, aboveFloor);
				// [MGOOOOOO] Kept under its head plane, which a reversed flyer has below it, where the other gravity would rest.
				if (zx::reversegravity::HeadRoom (rev, thing, z, floorheight, ceilingheight) < thing->height)
				{
					z = zx::reversegravity::RestZ (!rev, thing, floorheight, ceilingheight);
				}
			}
			else
			{
				z = groundheight;
				if (!keepOrientation)
				{
					resetpitch = false;
				}
			}
		}
		else if (thing->flags & MF_MISSILE)
		{
			z = floorheight + aboveFloor;
			if (z + thing->height > ceilingheight)
			{
				z = ceilingheight - thing->height;
			}
		}
		else
		{
			z = floorheight;
		}
	}
	if (!P_TeleportMove (thing, x, y, z, false))
	{
		return false;
	}
	if (player)
	{
		player->viewz = zx::reversegravity::HeightFromFeet (rev, thing, thing->z, player->viewheight);
		if (resetpitch)
		{
			player->mo->pitch = 0;
		}
	}
	if (!keepOrientation)
	{
		thing->angle = angle;
	}
	else
	{
		angle = thing->angle;
	}

	// [BC] Teleporting spectators do not create fog.
	if (thing && thing->player && thing->player->bSpectating)
	{
		useFog = false;
		sourceFog = false;
	}

	// Spawn teleport fog at source and destination
	// [rc4l] uzdoom@9e68983b4, adapted: upstream tests player->cheats & CF_PREDICTING. That flag is
	// never set here -- P_PredictPlayer is commented out because Zandronum predicts differently --
	// so this asks CLIENT_PREDICT_IsPredicting() instead, the same substitution p_mobj.cpp:2728
	// already makes. Without it a client replaying a tick that crosses a teleport line spawns a
	// fresh fog on every replay pass, because nothing gates the spechit SPAC_Cross loop on clients.
	const bool predicting = CLIENT_PREDICT_IsPredicting( );

	// [Kaori-Chani] features/net-snapshot: kept for the server block below, which sends
	// these where the client's own copy of the thing is too stale to place them.
	AActor *pFogs[2] = { NULL, NULL };
	if (sourceFog && !predicting)
	{
		fixed_t fogDelta = thing->flags & MF_MISSILE ? 0 : TELEFOGHEIGHT;
		// [rc4l] uzdoom@30acb7200: the departure fog comes from the actor's own property.
		pFogs[0] = P_SpawnTeleportFog(thing, oldx, oldy, oldz + fogDelta, true, true);
	}
	if (useFog)
	{
		if (!predicting)
		{
			fixed_t fogDelta = thing->flags & MF_MISSILE ? 0 : TELEFOGHEIGHT;
			an = angle >> ANGLETOFINESHIFT;
			// [rc4l] uzdoom@30acb7200: arrival fog, likewise from the actor's property.
			fixed_t fogx = x + 20*finecosine[an], fogy = y + 20*finesine[an];
			P_PortalOffset(x, y, fogx, fogy);
			pFogs[1] = P_SpawnTeleportFog(thing, fogx, fogy, thing->z + fogDelta, false, true);
		}
		if (thing->player)
		{
			// [RH] Zoom player's field of vision
			// [BC] && bHaltVelocity.
			if (telezoom && thing->player->mo == thing && bHaltVelocity)
				thing->player->FOV = MIN (175.f, thing->player->DesiredFOV + 45.f);
		}
	}
	// [BC] && bHaltVelocity.
	if (thing->player && (useFog || !keepOrientation) && bHaltVelocity)
	{
		// [Doruk-Aksoy] uzdoom@b6d0d5008e: Player.TeleportFreezeTime, none while a powerup carries NOTELEPORTFREEZE.
		thing->reactiontime = TeleportFreezeTics(thing);
	}
	if (thing->flags & MF_MISSILE)
	{
		angle >>= ANGLETOFINESHIFT;
		thing->velx = FixedMul (missilespeed, finecosine[angle]);
		thing->vely = FixedMul (missilespeed, finesine[angle]);
	}
	// [BC] && bHaltVelocity.
	else if (!keepOrientation && bHaltVelocity) // no fog doesn't alter the player's momentum
	{
		thing->velx = thing->vely = thing->velz = 0;
		// killough 10/98: kill all bobbing velocity too
		if (player)
			player->velx = player->vely = 0;
	}

	// [BC] If we're the server, update clients about this teleport.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		// [Kaori-Chani] features/net-snapshot: the fogs, and whether the server took them;
		// where it did, the flags below stand down.
		const bool bServerFogs = zx::netsnapshot::TeleportFogs( thing, pFogs );
		// [Kaori-Chani] features/net-snapshot: and the move, which a mirror draws as a jump.
		zx::netsnapshot::NoteTeleport( thing, false );

		SERVERCOMMANDS_TeleportThing( thing, sourceFog && !bServerFogs,
			useFog && !bServerFogs, ( useFog && bHaltVelocity ));

		// [BB] The clients start their reactiontime later on their end. Try to adjust for this.
		if ( thing->player && thing->reactiontime )
			SERVER_AdjustPlayersReactiontime ( static_cast<ULONG> ( thing->player - players ) );
	}

	return true;
}

// [rc4l] uzdoom@9e68983b4: norandom -- see the call in EV_Teleport.
static AActor *SelectTeleDest (int tid, int tag, bool norandom)
{
	AActor *searcher;

	// If tid is non-zero, select a destination from a matching actor at random.
	// If tag is also non-zero, the selection is restricted to actors in sectors
	// with a matching tag. If tid is zero and tag is non-zero, then the old Doom
	// behavior is used instead (return the first teleport dest found in a tagged
	// sector).

	// Compatibility hack for some maps that fell victim to a bug in the teleport code in 2.0.9x
	if (ib_compatflags & BCOMPATF_BADTELEPORTERS) tag = 0;

	if (tid != 0)
	{
		NActorIterator iterator (NAME_TeleportDest, tid);
		int count = 0;
		while ( (searcher = iterator.Next ()) )
		{
			if (tag == 0 || tagManager.SectorHasTag(searcher->Sector, tag))
			{
				count++;
			}
		}

		// If teleport dests were not found, the sector tag is ignored for the
		// following compatibility searches.
		// Do this only when tag is 0 because this is the only case that was defined in Hexen.
		if (count == 0)
		{
			if (tag == 0)
			{
				// Try to find a matching map spot (fixes Hexen MAP10)
				NActorIterator it2 (NAME_MapSpot, tid);
				searcher = it2.Next ();
				if (searcher == NULL)
				{
					// Try to find a matching non-blocking spot of any type (fixes Caldera MAP13)
					FActorIterator it3 (tid);
					searcher = it3.Next ();
					while (searcher != NULL && (searcher->flags & MF_SOLID))
					{
						searcher = it3.Next ();
					}
					return searcher;
				}
			}
		}
		else
		{
			if (count != 1 && !norandom)
			{
				count = 1 + (pr_teleport() % count);
			}
			searcher = NULL;
			while (count > 0)
			{
				searcher = iterator.Next ();
				if (tag == 0 || tagManager.SectorHasTag(searcher->Sector, tag))
				{
					count--;
				}
			}
		}
		return searcher;
	}

	if (tag != 0)
	{
		int secnum;

		FSectorTagIterator itr(tag);
		while ((secnum = itr.Next()) >= 0)
		{
			// Scanning the snext links of things in the sector will not work, because
			// TeleportDests have MF_NOSECTOR set. So you have to search *everything*.
			// [Doruk-Aksoy] features/teleport-dests searches it once and keeps what it found, in the same order.
			// If there is more than one sector with a matching tag, then the destination
			// in the lowest-numbered sector is returned, rather than the earliest placed
			// teleport destination. This means if 50 sectors have a matching tag and
			// only the last one has a destination, *every* actor is scanned at least 49
			// times. Yuck.
			searcher = zx::teleportdests::FirstIn(sectors + secnum);
			if (searcher != NULL)
				return searcher;
			// [Kaori-Chani] features/net-snapshot: a spectator's own teleport, on a level-3 client
			// holding the destination only as a mirror, in STAT_INFO where that walk never looks.
			searcher = zx::netsnapshot::FirstStandingMirrorIn(
				PClass::FindClass( NAME_TeleportDest ), sectors + secnum );
			if ( searcher != NULL )
				return searcher;
		}
	}

	return NULL;
}

bool EV_Teleport (int tid, int tag, line_t *line, int side, AActor *thing, bool fog,
				  bool sourceFog, bool keepOrientation, bool haltVelocity, bool keepHeight)
{
	AActor *searcher;
	fixed_t z;
	angle_t angle = 0;
	fixed_t s = 0, c = 0;
	fixed_t velx = 0, vely = 0;
	angle_t badangle = 0;
	angle_t	OldAngle;

	if (thing == NULL)
	{ // Teleport function called with an invalid actor
		return false;
	}
	if (thing->flags2 & MF2_NOTELEPORT)
	{
		return false;
	}
	if (side != 0)
	{ // Don't teleport if hit back of line, so you can get out of teleporter.
		return 0;
	}
	// [rc4l] uzdoom@9e68983b4: never draw the sync RNG while predicting -- pr_teleport() inside
	// SelectTeleDest would both advance it out of step with the server and possibly choose a
	// different destination than the one the server will send.
	searcher = SelectTeleDest (tid, tag, CLIENT_PREDICT_IsPredicting( ));
	if (searcher == NULL)
	{
		return false;
	}

	// [BC]
	OldAngle = thing->angle;

	// [RH] Lee Killough's changes for silent teleporters from BOOM
	if (keepOrientation && line)
	{
		// Get the angle between the exit thing and source linedef.
		// Rotate 90 degrees, so that walking perpendicularly across
		// teleporter linedef causes thing to exit in the direction
		// indicated by the exit thing.
		angle = R_PointToAngle2 (0, 0, line->dx, line->dy) - searcher->angle + ANG90;

		// Sine, cosine of angle adjustment
		s = finesine[angle>>ANGLETOFINESHIFT];
		c = finecosine[angle>>ANGLETOFINESHIFT];

		// Velocity of thing crossing teleporter linedef
		velx = thing->velx;
		vely = thing->vely;

		z = searcher->z;
	}
	else if (searcher->IsKindOf (PClass::FindClass(NAME_TeleportDest2)))
	{
		z = searcher->z;
	}
	else
	{
		z = ONFLOORZ;
	}
	if ((i_compatflags2 & COMPATF2_BADANGLES) && (thing->player != NULL))
	{
		badangle = 1 << ANGLETOFINESHIFT;
	}
	if (P_Teleport (thing, searcher->x, searcher->y, z, searcher->angle + badangle, fog, sourceFog, keepOrientation, haltVelocity, keepHeight))
	{
		// [RH] Lee Killough's changes for silent teleporters from BOOM
		if (!fog && line && keepOrientation)
		{
			// Rotate thing according to difference in angles
			thing->angle += angle;

			// Rotate thing's velocity to come out of exit just like it entered
			thing->velx = FixedMul(velx, c) - FixedMul(vely, s);
			thing->vely = FixedMul(vely, c) + FixedMul(velx, s);
		}
		if ((velx | vely) == 0 && thing->player != NULL && thing->player->mo == thing)
		{
			thing->player->mo->PlayIdle ();
		}

		// [BC] Adjust the thing's momentum if we didn't halt it.
		if ( haltVelocity == false )
		{
			// Get the angle between the exit thing and source linedef.
			// Rotate 90 degrees, so that walking perpendicularly across
			// teleporter linedef causes thing to exit in the direction
			// indicated by the exit thing.
//			angle = R_PointToAngle2 (0, 0, line->dx, line->dy) - searcher->angle + ANG90;
			angle = thing->angle - OldAngle;

			// Sine, cosine of angle adjustment
			s = finesine[angle>>ANGLETOFINESHIFT];
			c = finecosine[angle>>ANGLETOFINESHIFT];

			// Momentum of thing crossing teleporter linedef
			velx = thing->velx;
			vely = thing->vely;

			// Rotate thing's momentum to come out of exit just like it entered
			thing->velx = FixedMul(velx, c) - FixedMul(vely, s);
			thing->vely = FixedMul(vely, c) + FixedMul(velx, s);
		}
		return true;
	}
	return false;
}

//
// Silent linedef-based TELEPORTATION, by Lee Killough
// Primarily for rooms-over-rooms etc.
// This is the complete player-preserving kind of teleporter.
// It has advantages over the teleporter with thing exits.
//

// [RH] Modified to support different source and destination ids.
// [RH] Modified some more to be accurate.
bool EV_SilentLineTeleport (line_t *line, int side, AActor *thing, int id, INTBOOL reverse)
{
	int i;
	line_t *l;

	if (side || thing->flags2 & MF2_NOTELEPORT || !line || line->sidedef[1] == NULL)
		return false;

	FLineIdIterator itr(id);
	while ((i = itr.Next()) >= 0)
	{
		if (line-lines == i)
			continue;

		if ((l=lines+i) != line && l->backsector)
		{
			// Get the thing's position along the source linedef
			SDWORD pos;				// 30.2 fixed
			fixed_t nposx, nposy;	// offsets from line
			{
				SQWORD den;

				den = (SQWORD)((SQWORD)line->dx*line->dx + (SQWORD)line->dy*line->dy);
				if (den == 0)
				{
					pos = 0;
					nposx = 0;
					nposy = 0;
				}
				else
				{
					SQWORD num = (SQWORD)((SQWORD)((SQWORD)(thing->x-line->v1->x)*line->dx + 
								 (SQWORD)(thing->y-line->v1->y)*line->dy));
					if (num <= 0)
					{
						pos = 0;
					}
					else if (num >= den)
					{
						pos = 1<<30;
					}
					else
					{
						pos = (SDWORD)(num / (den>>30));
					}
					nposx = thing->x - line->v1->x - MulScale30 (line->dx, pos);
					nposy = thing->y - line->v1->y - MulScale30 (line->dy, pos);
				}
			}

			// Get the angle between the two linedefs, for rotating
			// orientation and velocity. Rotate 180 degrees, and flip
			// the position across the exit linedef, if reversed.
			angle_t angle =
				R_PointToAngle2(0, 0, l->dx, l->dy) -
				R_PointToAngle2(0, 0, line->dx, line->dy);

			if (!reverse)
			{
				angle += ANGLE_180;
				pos = (1<<30) - pos;
			}

			// Sine, cosine of angle adjustment
			fixed_t s = finesine[angle>>ANGLETOFINESHIFT];
			fixed_t c = finecosine[angle>>ANGLETOFINESHIFT];

			fixed_t x, y;

			// Rotate position along normal to match exit linedef
			x = DMulScale16 (nposx, c, -nposy, s);
			y = DMulScale16 (nposy, c,  nposx, s);

			// Interpolate position across the exit linedef
			x += l->v1->x + MulScale30 (pos, l->dx);
			y += l->v1->y + MulScale30 (pos, l->dy);

			// Whether this is a player, and if so, a pointer to its player_t.
			// Voodoo dolls are excluded by making sure thing->player->mo==thing.
			player_t *player = thing->player && thing->player->mo == thing ?
				thing->player : NULL;

			// [MGOOOOOO] features/reverse-gravity: a reversed thing's ground is the ceilings, measured in ground space.
			const bool rev = zx::reversegravity::Reversed(thing);
			auto groundAt = [&](const sector_t *sec) { return zx::reversegravity::ComputeGroundZ(rev, zx::reversegravity::GroundPlaneOf(rev, sec).ZatPoint(x, y).Raw()); };

			// Whether walking towards first side of exit linedef steps down
			bool stepdown = groundAt(l->frontsector) < groundAt(l->backsector);

			// Height of thing above ground
			fixed_t z = zx::reversegravity::GroundGap(rev, thing);

			// Side to exit the linedef on positionally.
			//
			// Notes:
			//
			// This flag concerns exit position, not momentum. Due to
			// roundoff error, the thing can land on either the left or
			// the right side of the exit linedef, and steps must be
			// taken to make sure it does not end up on the wrong side.
			//
			// Exit momentum is always towards side 1 in a reversed
			// teleporter, and always towards side 0 otherwise.
			//
			// Exiting positionally on side 1 is always safe, as far
			// as avoiding oscillations and stuck-in-wall problems,
			// but may not be optimum for non-reversed teleporters.
			//
			// Exiting on side 0 can cause oscillations if momentum
			// is towards side 1, as it is with reversed teleporters.
			//
			// Exiting on side 1 slightly improves player viewing
			// when going down a step on a non-reversed teleporter.

			int side = reverse || (player && stepdown);
			int fudge = FUDGEFACTOR;

			// Make sure we are on correct side of exit linedef.
			while (P_PointOnLineSidePrecise(x, y, l) != side && --fudge >= 0)
			{
				if (abs(l->dx) > abs(l->dy))
					y -= (l->dx < 0) != side ? -1 : 1;
				else
					x += (l->dy < 0) != side ? -1 : 1;
			}

			// Adjust z position to be same height above ground as before.
			// Ground level at the exit is measured as the higher of the
			// two floor heights at the exit linedef.
			const sector_t *exitsec = l->sidedef[stepdown]->sector;
			z = zx::reversegravity::RestZ(rev, thing, exitsec->floorplane.ZatPoint(x, y), exitsec->ceilingplane.ZatPoint(x, y)) + zx::reversegravity::GroundVelZ(rev, z);

			// Attempt to teleport, aborting if blocked
			if (!P_TeleportMove (thing, x, y, z, false))
			{
				return false;
			}

			if (thing == players[consoleplayer].camera)
			{
				R_ResetViewInterpolation ();
			}

			// Rotate thing's orientation according to difference in linedef angles
			thing->angle += angle;

			// Velocity of thing crossing teleporter linedef
			x = thing->velx;
			y = thing->vely;

			// Rotate thing's velocity to come out of exit just like it entered
			thing->velx = DMulScale16 (x, c, -y, s);
			thing->vely = DMulScale16 (y, c,  x, s);

			// Adjust a player's view, in case there has been a height change
			if (player && player->mo == thing)
			{
				// Adjust player's local copy of velocity
				x = player->velx;
				y = player->vely;
				player->velx = DMulScale16 (x, c, -y, s);
				player->vely = DMulScale16 (y, c,  x, s);

				// Save the current deltaviewheight, used in stepping
				fixed_t deltaviewheight = player->deltaviewheight;

				// Clear deltaviewheight, since we don't want any changes now
				player->deltaviewheight = 0;

				// Set player's view according to the newly set parameters
				P_CalcHeight(player);

				// Reset the delta to have the same dynamics as before
				player->deltaviewheight = deltaviewheight;
			}

			// [BC] If we're the server, send the message that this thing has been tele-
			// ported.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			{
				// [Kaori-Chani] features/net-snapshot: noted, so a mirror draws it as a jump.
				zx::netsnapshot::NoteTeleport( thing, false );
				SERVERCOMMANDS_TeleportThing( thing, false, false, false );

				// [BB] The clients start their reactiontime later on their end. Try to adjust for this.
				if ( thing->player && thing->reactiontime )
					SERVER_AdjustPlayersReactiontime ( static_cast<ULONG> ( thing->player - players ) );
			}

			return true;
		}
	}
	return false;
}

// [RH] Teleport anything matching other_tid to dest_tid
bool EV_TeleportOther (int other_tid, int dest_tid, bool fog)
{
	bool didSomething = false;

	if (other_tid != 0 && dest_tid != 0)
	{
		AActor *victim;
		FActorIterator iterator (other_tid);

		while ( (victim = iterator.Next ()) )
		{
			didSomething |= EV_Teleport (dest_tid, 0, NULL, 0, victim, fog, fog, !fog);
		}
	}

	return didSomething;
}

static bool DoGroupForOne (AActor *victim, AActor *source, AActor *dest, bool floorz, bool fog)
{
	int an = (dest->angle - source->angle) >> ANGLETOFINESHIFT;
	const fixedvec2 off = source->Vec2To(victim);
	fixed_t offX = off.x;
	fixed_t offY = off.y;
	angle_t offAngle = victim->angle - source->angle;
	fixed_t newX = DMulScale16 (offX, finecosine[an], -offY, finesine[an]);
	fixed_t newY = DMulScale16 (offX, finesine[an], offY, finecosine[an]);

	bool res =
		P_Teleport (victim, dest->x + newX,
							dest->y + newY,
							floorz ? ONFLOORZ : dest->z + victim->z - source->z,
							0, fog, fog, !fog);
	// P_Teleport only changes angle if fog is true
	victim->angle = dest->angle + offAngle;
	// [BB] If we change the angle of a player, we have to inform the client.
	// For proper demo recording, we inform all clients about the angle of
	// all players.
	if( victim->player && NETWORK_GetState() == NETSTATE_SERVER )
		SERVERCOMMANDS_SetThingAngleExact( victim );
	return res;
}

#if 0
static void MoveTheDecal (DBaseDecal *decal, fixed_t z, AActor *source, AActor *dest)
{
	int an = (dest->angle - source->angle) >> ANGLETOFINESHIFT;
	fixed_t offX = decal->x - source->x;
	fixed_t offY = decal->y - source->y;
	fixed_t newX = DMulScale16 (offX, finecosine[an], -offY, finesine[an]);
	fixed_t newY = DMulScale16 (offX, finesine[an], offY, finecosine[an]);

	decal->Relocate (dest->x + newX, dest->y + newY, dest->z + z - source->z);
}
#endif

// [RH] Teleport a group of actors centered around source_tid so
// that they become centered around dest_tid instead.
bool EV_TeleportGroup (int group_tid, AActor *victim, int source_tid, int dest_tid, bool moveSource, bool fog)
{
	AActor *sourceOrigin, *destOrigin;
	{
		FActorIterator iterator (source_tid);
		sourceOrigin = iterator.Next ();
	}
	if (sourceOrigin == NULL)
	{ // If there is no source origin, behave like TeleportOther
		return EV_TeleportOther (group_tid, dest_tid, fog);
	}

	{
		NActorIterator iterator (NAME_TeleportDest, dest_tid);
		destOrigin = iterator.Next ();
	}
	if (destOrigin == NULL)
	{
		return false;
	}

	bool didSomething = false;
	bool floorz = !destOrigin->IsKindOf (PClass::FindClass("TeleportDest2"));

	// Use the passed victim if group_tid is 0
	if (group_tid == 0 && victim != NULL)
	{
		didSomething = DoGroupForOne (victim, sourceOrigin, destOrigin, floorz, fog);
	}
	else
	{
		FActorIterator iterator (group_tid);

		// For each actor with tid matching arg0, move it to the same
		// position relative to destOrigin as it is relative to sourceOrigin
		// before the teleport.
		while ( (victim = iterator.Next ()) )
		{
			didSomething |= DoGroupForOne (victim, sourceOrigin, destOrigin, floorz, fog);
		}
	}

	if (moveSource && didSomething)
	{
		didSomething |=
			P_Teleport (sourceOrigin, destOrigin->x, destOrigin->y,
				floorz ? ONFLOORZ : destOrigin->z, 0, false, false, true);
		sourceOrigin->angle = destOrigin->angle;
	}

	return didSomething;
}

// [RH] Teleport a group of actors in a sector. Source_tid is used as a
// reference point so that they end up in the same position relative to
// dest_tid. Group_tid can be used to not teleport all actors in the sector.
bool EV_TeleportSector (int tag, int source_tid, int dest_tid, bool fog, int group_tid)
{
	AActor *sourceOrigin, *destOrigin;
	{
		FActorIterator iterator (source_tid);
		sourceOrigin = iterator.Next ();
	}
	if (sourceOrigin == NULL)
	{
		return false;
	}
	{
		NActorIterator iterator (NAME_TeleportDest, dest_tid);
		destOrigin = iterator.Next ();
	}
	if (destOrigin == NULL)
	{
		return false;
	}

	bool didSomething = false;
	// [Doruk-Aksoy] features/actor-refs: the group may be a reference, resolved once for every sector.
	const zx::actorrefs::TidMatch group (group_tid);
	bool floorz = !destOrigin->IsKindOf (PClass::FindClass("TeleportDest2"));
	int secnum;

	secnum = -1;
	FSectorTagIterator itr(tag);
	while ((secnum = itr.Next()) >= 0)
	{
		msecnode_t *node;
		const sector_t * const sec = &sectors[secnum];

		for (node = sec->touching_thinglist; node; )
		{
			AActor *actor = node->m_thing;
			msecnode_t *next = node->m_snext;

			// possibly limit actors by group
			if (actor != NULL && (group_tid == 0 || group.Matches (actor)))
			{
				didSomething |= DoGroupForOne (actor, sourceOrigin, destOrigin, floorz, fog);
			}
			node = next;
		}

#if 0
		if (group_tid == 0 && !fog)
		{
			int lineindex;
			for (lineindex = sec->linecount-1; lineindex >= 0; --lineindex)
			{
				line_t *line = sec->lines[lineindex];
				int wallnum;

				wallnum = line->sidenum[(line->backsector == sec)];
				if (wallnum != -1)
				{
					side_t *wall = &sides[wallnum];
					ADecal *decal = wall->BoundActors;

					while (decal != NULL)
					{
						ADecal *next = (ADecal *)decal->snext;
						MoveTheDecal (decal, decal->GetRealZ (wall), sourceOrigin, destOrigin);	
						decal = next;
					}
				}
			}
		}
#endif
	}
	return didSomething;
}
