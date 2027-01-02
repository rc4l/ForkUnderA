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
// DESCRIPTION:  none
//		Implements special effects:
//		Texture animation, height or lighting changes
//		 according to adjacent sectors, respective
//		 utility functions, etc.
//
//-----------------------------------------------------------------------------

#ifndef __P_SPEC__
#define __P_SPEC__

#include "dsectoreffect.h"
#include "doomdata.h"
#include "r_state.h"

// [Kaori-Chani] features/net-snapshot: the movers below befriend these, each of which reads
// one class's m_SnapSeen to answer whether a snapshot record owns a sector's plane. Declared
// rather than included: the module's own header would make this stock header depend on it,
// and a namespace and six signatures are all the friend declarations need.
namespace zx { namespace netsnapshot {
bool MoverPlatOwnsPlane (sector_t *sec);
bool MoverFloorOwnsPlane (sector_t *sec);
bool MoverCeilingOwnsPlane (sector_t *sec);
bool MoverDoorOwnsPlane (sector_t *sec);
bool MoverElevatorOwnsPlane (sector_t *sec);
bool MoverPillarOwnsPlane (sector_t *sec);
} }

class FScanner;
struct level_info_t;

//jff 2/23/98 identify the special classes that can share sectors

typedef enum
{
	floor_special,
	ceiling_special,
	lighting_special,
} special_e;

// killough 3/7/98: Add generalized scroll effects

class DScroller : public DThinker
{
	DECLARE_CLASS (DScroller, DThinker)
	HAS_OBJECT_POINTERS
public:
	// [Kaori-Chani] features/net-snapshot: what the mover capture needs to read off a scroller
	// without reaching into it. SnapDump is defined with the class.
	bool IsAccelerative() const { return m_Accel != 0; }
	bool HasControl() const { return m_Control != -1; }
	// [Kaori-Chani] features/net-snapshot: what the join's own command carries for a
	// scroller, which DoScroller's arguments leave out.
	void SetLastHeight( fixed_t height ) { m_LastHeight = height; }
	void SetVelocity( fixed_t vdx, fixed_t vdy ) { m_vdx = vdx; m_vdy = vdy; }
	int ScrollType() const { return (int)m_Type; }
	int Affectee() const { return m_Affectee; }
	fixed_t LastHeight() const { return m_LastHeight; }
	fixed_t VelocityX() const { return m_vdx; }
	fixed_t VelocityY() const { return m_vdy; }
	void SnapDump() const;
	enum EScrollType
	{
		sc_side,
		sc_floor,
		sc_ceiling,
		sc_carry,
		sc_carry_ceiling,	// killough 4/11/98: carry objects hanging on ceilings
	};
	enum EScrollPos
	{
		scw_top=1,
		scw_mid=2,
		scw_bottom=4,
		scw_all=7,
	};
	
	DScroller (EScrollType type, fixed_t dx, fixed_t dy, int control, int affectee, int accel, int scrollpos = scw_all);
	DScroller (fixed_t dx, fixed_t dy, const line_t *l, int control, int accel, int scrollpos = scw_all);
	void Destroy();

	void Serialize (FArchive &arc);
	void Tick ();

	bool AffectsWall (int wallnum) const { return m_Type == sc_side && m_Affectee == wallnum; }
	int GetWallNum () const { return m_Type == sc_side ? m_Affectee : -1; }
	void SetRate (fixed_t dx, fixed_t dy) { m_dx = dx; m_dy = dy; }
	bool IsType (EScrollType type) const { return type == m_Type; }
	int GetAffectee () const { return m_Affectee; }
	int GetScrollParts() const { return m_Parts; }

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );

protected:
	EScrollType m_Type;		// Type of scroll effect
	fixed_t m_dx, m_dy;		// (dx,dy) scroll speeds
	int m_Affectee;			// Number of affected sidedef, sector, tag, or whatever
	int m_Control;			// Control sector (-1 if none) used to control scrolling
	fixed_t m_LastHeight;	// Last known height of control sector
	fixed_t m_vdx, m_vdy;	// Accumulated velocity if accelerative
	int m_Accel;			// Whether it's accelerative
	int m_Parts;			// Which parts of a sidedef are being scrolled?
	TObjPtr<DInterpolation> m_Interpolations[3];

private:
	DScroller ();
};

// Factor to scale scrolling effect into mobj-carrying properties = 3/32.
// (This is so scrolling floors and objects on them can move at same speed.)
enum { CARRYFACTOR = (3 << FRACBITS) >> 5 };

// phares 3/20/98: added new model of Pushers for push/pull effects

class DPusher : public DThinker
{
	DECLARE_CLASS (DPusher, DThinker)
	HAS_OBJECT_POINTERS
public:
	// [Doruk-Aksoy] Whether any pusher exists, one destroyed but not yet collected included.
	static bool AnyLive() { return s_live > 0; }
	~DPusher() { --s_live; }
	// [Kaori-Chani] features/net-snapshot: as for DScroller above.
	bool IsPoint() const { return m_Type == p_push; }
	void SnapDump() const;
	// [Kaori-Chani] features/net-snapshot: the echo the join's command matches a record by.
	int PushType() const { return (int)m_Type; }
	int Affectee() const { return m_Affectee; }
	int PointX() const { return m_X; }
	int PointY() const { return m_Y; }
	int PointRadius() const { return m_Radius; }
	unsigned short SourceNetID() const { return m_SourceNetID; }
	// The server's own source, whose id a join record carries; m_SourceNetID is what a
	// client was told and is zero here.
	AActor *SourceActor() const { return const_cast<TObjPtr<AActor> &>( m_Source ); }
	// [Kaori-Chani] features/net-snapshot: a point pusher a client was told about, whose
	// source actor it may not have yet. The id is kept so a later lookup is a re-resolve
	// rather than a guess, and m_bSourceSeen records that it resolved once. Client only, so
	// neither is serialised; defaulted, because the hook that calls this is step 3's.
	void SetPointSource( int x, int y, int radius, unsigned short netID )
	{
		m_X = x;
		m_Y = y;
		m_Radius = radius;
		m_SourceNetID = netID;
		m_bSourceSeen = ( m_Source != NULL );
	}
	unsigned short m_SourceNetID = 0;
	bool m_bSourceSeen = false;
	static int s_live;	// [Doruk-Aksoy] every pusher's constructor and destructor count here
	enum EPusher
	{
		p_push,
		p_pull,
		p_wind,
		p_current
	};

	DPusher ();
	DPusher (EPusher type, line_t *l, int magnitude, int angle, AActor *source, int affectee);
	void Serialize (FArchive &arc);
	int CheckForSectorMatch (EPusher type, int tag);
	void ChangeValues (int magnitude, int angle)
	{
		// [BB] Save the original input angle value. This makes it easier to inform the clients about this pusher.
		m_Angle = angle;

		angle_t ang = ((angle_t)(angle<<24)) >> ANGLETOFINESHIFT;
		m_Xmag = (int)((magnitude * finecosine[ang]) >> FRACBITS);
		m_Ymag = (int)((magnitude * finesine[ang]) >> FRACBITS);
		m_Magnitude = magnitude;
	}

	void Tick ();

	// [BB] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

protected:
	EPusher m_Type;
	TObjPtr<AActor> m_Source;// Point source if point pusher
	int m_Xmag;				// X Strength
	int m_Ymag;				// Y Strength
	int m_Magnitude;		// Vector strength for point pusher
	int m_Radius;			// Effective radius for point pusher
	int m_X;				// X of point source if point pusher
	int m_Y;				// Y of point source if point pusher
	int m_Affectee;			// Number of affected sector

	// [BB]
	line_t *m_pLine;
	int m_Angle;

	friend bool PIT_PushThing (AActor *thing);
};

bool PIT_PushThing (AActor *thing);

// Define values for map objects
#define MO_TELEPORTMAN			14

// Flags for P_SectorDamage
#define DAMAGE_PLAYERS				1
#define DAMAGE_NONPLAYERS			2
#define DAMAGE_IN_AIR				4
#define DAMAGE_SUBCLASSES_PROTECT	8
#define DAMAGE_NO_ARMOR				16	// [Doruk-Aksoy] UZDoom's: the damage skips armour.


// [RH] If a deathmatch game, checks to see if noexit is enabled.
//		If so, it kills the player and returns false. Otherwise,
//		it returns true, and the player is allowed to live.
bool	CheckIfExitIsGood (AActor *self, level_info_t *info);

// at map load
void	P_SpawnSpecials (void);

// every tic
void	P_UpdateSpecials (void);

// when needed
// [Doruk-Aksoy] features/portals: `from` is where the actor uses the line from when that is through a portal, NULL where it stands.
struct FPortalPos;
bool	P_ActivateLine (line_t *ld, AActor *mo, int side, int activationType, const FPortalPos *from = NULL);
bool	P_TestActivateLine (line_t *ld, AActor *mo, int side, int activationType, const FPortalPos *from = NULL);

void 	P_PlayerInSpecialSector (player_t *player, sector_t * sector=NULL);
// [Doruk-Aksoy] features/sector-damage: any actor in a damaging sector, a sector's own damage as Sector_SetDamage sets it, and whether two are the same.
void P_ActorInSpecialSector (AActor *victim, sector_t *sector = NULL);
void P_SetSectorDamage (sector_t *sec, int amount, FName type, int interval, int leak);
bool P_SameSectorDamage (const sectordamage_t &a, const sectordamage_t &b);
// [Doruk-Aksoy] features/sector-damage: whether this map's sector specials follow UZDoom's rule for UDMF, for ComputeNamedSpecial and ComputeSpecialDamage.
bool P_UdmfSectorSpecials ();
void	P_PlayerOnSpecialFlat (player_t *player, int floorType);
// [Doruk-Aksoy] uzdoom@34dc20451: a TERRAIN flat's damage on any actor, and whether a sector damages an actor at all.
void	P_ActorOnSpecialFlat (AActor *victim, int floorType);
bool	P_SectorDamages (AActor *victim, sector_t *sector);
void	P_SectorDamage(int tag, int amount, FName type, const PClass *protectClass, int flags);
void	P_SetSectorFriction (int tag, int amount, bool alterFlag);

// [rc4l] uzdoom@ea7ba9dba: shared by P_SetSectorFriction and per-actor friction, which needs the
// same friction -> movefactor curve.
inline fixed_t FrictionToMoveFactor(fixed_t friction)
{
	fixed_t movefactor;

	// [RH] Twiddled these values so that velocity on ice (with
	//		friction 0xf900) is the same as in Heretic/Hexen.
	if (friction >= ORIG_FRICTION)	// ice
//		movefactor = ((0x10092 - friction)*(0x70))/0x158;
		movefactor = ((0x10092 - friction) * 1024) / 4352 + 568;
	else
		movefactor = ((friction - 0xDB34)*(0xA))/0x80;

	// killough 8/28/98: prevent odd situations
	if (movefactor < 32)
		movefactor = 32;

	return movefactor;
}

// [Zandronum] `allowclient` is Zandronum extension to prevent accidental execution
// by clients unless explicitly allowed to do so.
// [rc4l] Carries both parameters: Zandronum's `allowclient` (clients must not award a secret
// unless told to) and upstream's `sectornum` (uzdoom@8f5683e23, for the showsecretsector message).
// Upstream replaced the 4th argument; we cannot, so sectornum is appended and defaults to -1 = unknown.
void P_GiveSecret(AActor *actor, bool printmessage, bool playsound, bool allowclient = false, int sectornum = -1);

//
// getSide()
// Will return a side_t*
//	given the number of the current sector,
//	the line number, and the side (0/1) that you want.
//
inline side_t *getSide (int currentSector, int line, int side)
{
	return (sectors[currentSector].lines[line])->sidedef[side];
}

//
// getSector()
// Will return a sector_t*
//	given the number of the current sector,
//	the line number and the side (0/1) that you want.
//
inline sector_t *getSector (int currentSector, int line, int side)
{
	return (sectors[currentSector].lines[line])->sidedef[side]->sector;
}


//
// twoSided()
// Given the sector number and the line number,
//	it will tell you whether the line is two-sided or not.
//
inline int twoSided (int sector, int line)
{
	return (sectors[sector].lines[line])->flags & ML_TWOSIDED;
}

//
// getNextSector()
// Return sector_t * of sector next to current.
// NULL if not two-sided line
//
inline sector_t *getNextSector (line_t *line, const sector_t *sec)
{
	if (!(line->flags & ML_TWOSIDED))
		return NULL;

	return line->frontsector == sec ?
		   (line->backsector != sec ? line->backsector : NULL) :
	       line->frontsector;
}


#include "p_tags.h"

//
// P_LIGHTS
//

class DLighting : public DSectorEffect
{
	DECLARE_CLASS (DLighting, DSectorEffect)
public:
	DLighting (sector_t *sector);

	// [BB] Necessary for GAME_ResetMap
	bool bNotMapSpawned;
protected:
	DLighting ();
};

class DFireFlicker : public DLighting
{
	DECLARE_CLASS (DFireFlicker, DLighting)
public:
	DFireFlicker (sector_t *sector);
	DFireFlicker (sector_t *sector, int upper, int lower);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );
protected:
	int 		m_Count;
	int 		m_MaxLight;
	int 		m_MinLight;
private:
	DFireFlicker ();
};

class DFlicker : public DLighting
{
	DECLARE_CLASS (DFlicker, DLighting)
public:
	DFlicker (sector_t *sector, int upper, int lower);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );
protected:
	int 		m_Count;
	int 		m_MaxLight;
	int 		m_MinLight;
private:
	DFlicker ();
};

class DLightFlash : public DLighting
{
	DECLARE_CLASS (DLightFlash, DLighting)
public:
	DLightFlash (sector_t *sector);
	DLightFlash (sector_t *sector, int min, int max);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	void		SetCount( LONG lCount );
protected:
	int 		m_Count;
	int 		m_MaxLight;
	int 		m_MinLight;
	int 		m_MaxTime;
	int 		m_MinTime;
private:
	DLightFlash ();
};

class DStrobe : public DLighting
{
	DECLARE_CLASS (DStrobe, DLighting)
public:
	DStrobe (sector_t *sector, int utics, int ltics, bool inSync);
	DStrobe (sector_t *sector, int upper, int lower, int utics, int ltics);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	void		SetCount( LONG lCount );
protected:
	int 		m_Count;
	int 		m_MinLight;
	int 		m_MaxLight;
	int 		m_DarkTime;
	int 		m_BrightTime;
private:
	DStrobe ();
};

class DGlow : public DLighting
{
	DECLARE_CLASS (DGlow, DLighting)
public:
	DGlow (sector_t *sector);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void		UpdateToClient( ULONG ulClient );
protected:
	int 		m_MinLight;
	int 		m_MaxLight;
	int 		m_Direction;
private:
	DGlow ();
};

// [RH] Glow from Light_Glow and Light_Fade specials
class DGlow2 : public DLighting
{
	DECLARE_CLASS (DGlow2, DLighting)
public:
	DGlow2 (sector_t *sector, int start, int end, int tics, bool oneshot);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void		UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	void		SetTics( LONG lTics );
protected:
	int			m_Start;
	int			m_End;
	int			m_MaxTics;
	int			m_Tics;
	bool		m_OneShot;
private:
	DGlow2 ();
};

// [RH] Phased light thinker
class DPhased : public DLighting
{
	DECLARE_CLASS (DPhased, DLighting)
public:
	DPhased (sector_t *sector);
	DPhased (sector_t *sector, int baselevel, int phase);
	void		Serialize (FArchive &arc);
	void		Tick ();

	// [BC] Create this object for this new client entering the game.
	void		UpdateToClient( ULONG ulClient );
protected:
	BYTE		m_BaseLevel;
	BYTE		m_Phase;
private:
	DPhased ();
	DPhased (sector_t *sector, int baselevel);
	int PhaseHelper (sector_t *sector, int index, int light, sector_t *prev);
};

#define GLOWSPEED				8
#define STROBEBRIGHT			5
#define FASTDARK				15
#define SLOWDARK				TICRATE

void	EV_StartLightFlickering (int tag, int upper, int lower);
void	EV_StartLightStrobing (int tag, int upper, int lower, int utics, int ltics);
void	EV_StartLightStrobing (int tag, int utics, int ltics);
void	EV_TurnTagLightsOff (int tag);
void	EV_LightTurnOn (int tag, int bright);
void	EV_LightTurnOnPartway (int tag, fixed_t frac);	// killough 10/98
void	EV_LightChange (int tag, int value);
void	EV_StopLightEffect (int tag);

void	P_SpawnGlowingLight (sector_t *sector);

void	EV_StartLightGlowing (int tag, int upper, int lower, int tics);
void	EV_StartLightFading (int tag, int value, int tics);


//
// P_SWITCH
//

#define BUTTONTIME TICRATE		// 1 second, in ticks. 

bool	P_ChangeSwitchTexture (side_t *side, int useAgain, int special, bool *quest=NULL);	// [Doruk-Aksoy] int special, past 255
bool	P_CheckSwitchRange(AActor *user, line_t *line, int sideno, const FPortalPos *from = NULL);

//
// P_PLATS
//
class DPlat : public DMovingFloor
{
	DECLARE_CLASS (DPlat, DMovingFloor)
public:
	// [Kaori-Chani] features/net-snapshot: a platform's wait and count reach the wire, so the
	// capture reads them through accessors rather than being made a friend.
	int		GetCount( void ) const { return m_Count; }
	int		GetWait( void ) const { return m_Wait; }
	// [Kaori-Chani] features/net-snapshot: as GetCount and GetWait above, which 2.1 added for
	// the same reason -- fua_snap_sectorcheck reports what a join-time DoPlat does not carry.
	int		GetCrush( void ) const { return m_Crush; }
	enum EPlatState
	{
		up,
		down,
		waiting,
		in_stasis
	};

	enum EPlatType
	{
		platPerpetualRaise,
		platDownWaitUpStay,
		platDownWaitUpStayStone,
		platUpWaitDownStay,
		platUpNearestWaitDownStay,
		platDownByValue,
		platUpByValue,
		platUpByValueStay,
		platRaiseAndStay,
		platToggle,
		platDownToNearestFloor,
		platDownToLowestCeiling,
		platRaiseAndStayLockout,
	};

	// [BC] Make this constructor public to clients can create it.
	DPlat (sector_t *sector);

	void Serialize (FArchive &arc);
	void Tick ();

	EPlatType GetType () const { return m_Type; }	// [Doruk-Aksoy] features/smart-chase
	bool IsLift() const { return m_Type == platDownWaitUpStay || m_Type == platDownWaitUpStayStone; }

	// [BC] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	fixed_t	GetLow( void );
	void	SetLow( fixed_t Low );

	fixed_t	GetHigh( void );
	void	SetHigh( fixed_t High );

	EPlatState	GetStatus( void );
	void		SetStatus( LONG lStatus );

	// [rc4l] features/quake-movement: +ELEVATORJUMP needs the rate a moving floor is
	// carrying the player at. DPlat had a setter but no getter.
	fixed_t		GetSpeed( void ) const { return m_Speed; }

	void	SetType( EPlatType Type );
	void	SetCrush( LONG lCrush );
	void	SetTag( LONG lTag );
	void	SetSpeed( LONG lSpeed );
	void	SetDelay( LONG lDelay );

	// [BC] Make this public so clients can use it.
	void PlayPlatSound (const char *sound);
	// [Doruk-Aksoy] uzdoom@c58e98cc7f: a stone lift moves with the floor's sound, any other the platform's; and P_PlatSoundSector's number for it.
	const char *GetSoundByType () const { return m_Type == platDownWaitUpStayStone ? "Floor" : "Platform"; }
	int GetSoundNetType () const { return m_Type == platDownWaitUpStayStone ? 3 : 1; }

protected:

	fixed_t 	m_Speed;
	fixed_t 	m_Low;
	fixed_t 	m_High;
	int 		m_Wait;
	int 		m_Count;
	EPlatState	m_Status;
	EPlatState	m_OldStatus;
	int			m_Crush;
	int 		m_Tag;
	EPlatType	m_Type;

	// [BC] This is the platform's unique network ID.
	int			m_PlatID;

	void Reactivate ();
	void Stop ();

private:
	DPlat ();

	friend bool	EV_DoPlat (int tag, line_t *line, EPlatType type,
						   int height, int speed, int delay, int lip, int change);
	friend void EV_StopPlat (int tag, bool remove);
	friend void P_ActivateInStasis (int tag);

	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- a platform; m_SnapSeen decides whether the plane is taken.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	Destroy();
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverPlat & s, BYTE flags );
protected:
	bool		m_SnapBlocked = false;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverPlatOwnsPlane (sector_t *sec);
};

bool EV_DoPlat (int tag, line_t *line, DPlat::EPlatType type,
				int height, int speed, int delay, int lip, int change);
void EV_StopPlat (int tag, bool remove);
void P_ActivateInStasis (int tag);

//
// [RH]
// P_PILLAR
//

class DPillar : public DMover
{
	DECLARE_CLASS (DPillar, DMover)
	HAS_OBJECT_POINTERS
public:
	enum EPillar
	{
		pillarBuild,
		pillarOpen

	};

	DPillar (sector_t *sector, EPillar type, fixed_t speed, fixed_t height,
			 fixed_t height2, int crush, bool hexencrush);

	// [BC] New constructor where we just pass in the sector.
	DPillar (sector_t *sector);

	void Serialize (FArchive &arc);
	void Tick ();
	void Destroy();

	// [BC] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	void	SetType( EPillar Type );
	EPillar	GetType( );
	void	SetFloorSpeed( LONG lSpeed );
	LONG	GetFloorSpeed( );
	void	SetCeilingSpeed( LONG lSpeed );
	LONG	GetCeilingSpeed( );
	void	SetFloorTarget( LONG lTarget );
	LONG	GetFloorTarget( );
	void	SetCeilingTarget( LONG lTarget );
	LONG	GetCeilingTarget( );
	LONG	GetCrush( void );
	void	SetCrush( LONG Crush );
	bool	GetHexencrush( void );
	void	SetHexencrush( bool hexencrush );

protected:
	EPillar		m_Type;
	fixed_t		m_FloorSpeed;
	fixed_t		m_CeilingSpeed;
	fixed_t		m_FloorTarget;
	fixed_t		m_CeilingTarget;
	int			m_Crush;
	bool		m_Hexencrush;
	TObjPtr<DInterpolation> m_Interp_Ceiling;
	TObjPtr<DInterpolation> m_Interp_Floor;

	// [BC] This is the pillar's unique network ID.
	int			m_PillarID;

private:
	DPillar ();

	// [BC] Make this a friend.
	friend bool	EV_DoPillar (DPillar::EPillar type, line_t *line, int tag, fixed_t speed, fixed_t height,
							 fixed_t height2, int crush);

	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- a pillar. Here m_SnapBlocked is a
	// SNAPMV_PLANE_* mask rather than a flag.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverPillar & s );
protected:
	BYTE		m_SnapBlocked = 0;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverPillarOwnsPlane (sector_t *sec);
};

// [Kaori-Chani] features/net-snapshot: a pillar's sound, for a client whose DoPillar handler
// is gated and whose sound therefore arrives keyed on the sector.
void P_PillarSoundSector (sector_t *sec);

// [rc4l] uzdoom@c3c22315d -- takes the activating line so a zero tag can act on its back sector.
bool EV_DoPillar (DPillar::EPillar type, line_t *line, int tag, fixed_t speed, fixed_t height,
				  fixed_t height2, int crush, bool hexencrush);

//
// P_DOORS
//
class DDoor : public DMovingCeiling
{
	DECLARE_CLASS (DDoor, DMovingCeiling)
public:
	enum EVlDoor
	{
		doorClose,
		doorOpen,
		doorRaise,
		doorRaiseIn5Mins,	// [Doruk-Aksoy] UZDoom's doorWaitRaise: waits topcountdown tics and then raises
		doorCloseWaitOpen,
		doorWaitClose,		// [Doruk-Aksoy] features/line-specials: UZDoom's open door waiting topcountdown tics and then closing as doorRaise
	};

	DDoor (sector_t *sector);
	// [BC] Added option to create doors soundlessly.
	DDoor (sector_t *sec, EVlDoor type, fixed_t speed, int delay, int lightTag, bool bNoSound = false, int topcountdown = 0);

	void Serialize (FArchive &arc);
	void Tick ();

	// [BC] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	int		GetDirection( void );
	void	SetDirection( LONG lDirection );

	LONG	GetID( void );
	void	SetID( LONG lID );

	EVlDoor	GetType( void );
	void	SetType( EVlDoor Type );

	LONG	GetSpeed( void );
	void	SetSpeed( LONG lSpeed );

	LONG	GetLightTag( void );
	void	SetLightTag( LONG lTag );

	// [Kaori-Chani] features/net-snapshot: the wait a door is counting, which is what
	// fua_snap_sectorcheck reads to place a record drop inside that wait.
	int		GetTopCountdown( void );
	int		GetTopWait( void );

protected:
	EVlDoor		m_Type;
	fixed_t 	m_TopDist;
	fixed_t		m_BotDist, m_OldFloorDist;
	vertex_t	*m_BotSpot;
	fixed_t 	m_Speed;

	// 1 = up, 0 = waiting at top, -1 = down
	int 		m_Direction;
	
	// tics to wait at the top
	int 		m_TopWait;
	// (keep in case a door going down is reset)
	// when it reaches 0, start going down
	int 		m_TopCountdown;

	int			m_LightTag;

	// [BC] Make this public so clients can call it.
public:
	void DoorSound (bool raise, class DSeqNode *curseq=NULL) const;
protected:

	// [BC] This is the door's unique network ID.
	int			m_DoorID;

	friend bool	EV_DoDoor (DDoor::EVlDoor type, line_t *line, AActor *thing,
						   int tag, int speed, int delay, int lock,
						   int lightTag, bool boomgen, int topcountdown);
	friend void P_SpawnDoorCloseIn30 (sector_t *sec);
	friend void P_SpawnDoorRaiseIn5Mins (sector_t *sec);
private:
	DDoor ();


	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- a door; directions 0 and 2 are this class's at-rest states.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	Destroy();
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverDoor & s, BYTE flags );
protected:
	bool		m_SnapBlocked = false;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverDoorOwnsPlane (sector_t *sec);
};

// [Doruk-Aksoy] topcountdown: the tics doorRaiseIn5Mins and doorWaitClose wait first (features/line-specials).
bool EV_DoDoor (DDoor::EVlDoor type, line_t *line, AActor *thing,
				int tag, int speed, int delay, int lock,
				int lightTag, bool boomgen = false, int topcountdown = 0);
void P_SpawnDoorCloseIn30 (sector_t *sec);
void P_SpawnDoorRaiseIn5Mins (sector_t *sec);
// [Kaori-Chani] features/net-snapshot: client_PlayPlatSound's switch by sector, for a client
// whose plat a record has yet to make. Type 2 starts Silence itself, as that switch does.
void P_PlatSoundSector (sector_t *sec, int type);
// [Kaori-Chani] features/net-snapshot: DCeiling::PlayCeilingSound's body, which reads only the
// sector and m_Silent, so a client with no ceiling can play it from those two.
void P_CeilingSoundSector (sector_t *sec, int silent);
// [Kaori-Chani] features/net-snapshot: the floor sound's body by sector, for a client whose
// floor a record has yet to make. DFloor and DElevator both call it, as they always did.
void P_FloorSoundSector (sector_t *sec);
// [Kaori-Chani] features/net-snapshot: DoorSound's body by sector, choice being DoorSound's 0-3.
void P_DoorSoundSector (sector_t *sec, int choice, class DSeqNode *curseq);

class DAnimatedDoor : public DMovingCeiling
{
	DECLARE_CLASS (DAnimatedDoor, DMovingCeiling)
public:
	// [Doruk-Aksoy] features/line-specials: UZDoom's, Door_Animated opening a door and Door_AnimatedClose only closing a waiting one.
	enum EADType
	{
		adOpenClose,
		adClose
	};

	DAnimatedDoor (sector_t *sector);
	DAnimatedDoor (sector_t *sec, line_t *line, int speed, int delay, FDoorAnimation *anim);

	void Serialize (FArchive &arc);
	void Tick ();

	bool StartClosing ();
protected:
	line_t *m_Line1, *m_Line2;
	int m_Frame;
	FDoorAnimation *m_DoorAnim;
	int m_Timer;
	fixed_t m_BotDist;
	int m_Status;
	enum
	{
		Opening,
		Waiting,
		Closing,
		Dead
	};
	int m_Speed;
	int m_Delay;
	bool m_SetBlocking1, m_SetBlocking2;

	friend bool EV_SlidingDoor (line_t *line, AActor *thing, int tag, int speed, int delay, EADType type);
private:
	DAnimatedDoor ();
};

bool EV_SlidingDoor (line_t *line, AActor *thing, int tag, int speed, int delay, DAnimatedDoor::EADType type = DAnimatedDoor::adOpenClose);

//
// P_CEILNG
//

// [RH] Changed these
class DCeiling : public DMovingCeiling
{
	DECLARE_CLASS (DCeiling, DMovingCeiling)
public:
	enum ECeiling
	{
		ceilLowerByValue,
		ceilRaiseByValue,
		ceilMoveToValue,
		ceilLowerToHighestFloor,
		ceilLowerInstant,
		ceilRaiseInstant,
		ceilCrushAndRaise,
		ceilLowerAndCrush,
		ceilLowerAndCrushDist,
		ceilCrushRaiseAndStay,
		ceilRaiseToNearest,
		ceilLowerToLowest,
		ceilLowerToFloor,

		// The following are only used by Generic_Ceiling
		ceilRaiseToHighest,
		ceilLowerToHighest,
		ceilRaiseToLowest,
		ceilLowerToNearest,
		ceilRaiseToHighestFloor,
		ceilRaiseToFloor,
		ceilRaiseByTexture,
		ceilLowerByTexture,

		genCeilingChg0,
		genCeilingChgT,
		genCeilingChg
	};

	DCeiling (sector_t *sec);
	DCeiling (sector_t *sec, fixed_t speed1, fixed_t speed2, int silent);

	void Serialize (FArchive &arc);
	void Tick ();

	// [Doruk-Aksoy] crushmode is features/line-specials' CrushMode, where false and true still pick Doom's and Hexen's.
	static DCeiling *Create(sector_t *sec, DCeiling::ECeiling type, line_t *line, int tag,
						fixed_t speed, fixed_t speed2, fixed_t height,
						int crush, int silent, int change, int crushmode);

	// [BC] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

	// [BC] Make this public so clients can use it.
	void PlayCeilingSound ();

	// [MGOOOOOO] Lets go of its drawing between tics where it gets to its end in one, and says whether it did.
	bool StopInterpolationIfInstant ();

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	fixed_t	GetTopHeight( void );
	void	SetTopHeight( fixed_t TopHeight );

	fixed_t	GetBottomHeight( void );
	void	SetBottomHeight( fixed_t BottomHeight );

	fixed_t	GetSpeed( void );
	void	SetSpeed( fixed_t Speed );

	LONG	GetDirection( void );
	void	SetDirection( LONG lDirection );

	ECeiling	GetType( void );
	void		SetType( ECeiling Type );

	LONG	GetCrush( void );
	void	SetCrush( LONG lCrush );

	bool	GetHexencrush( void );
	void	SetHexencrush( bool Hexencrush );

protected:
	ECeiling	m_Type;
	fixed_t 	m_BottomHeight;
	fixed_t 	m_TopHeight;
	fixed_t 	m_Speed;
	fixed_t		m_Speed1;		// [RH] dnspeed of crushers
	fixed_t		m_Speed2;		// [RH] upspeed of crushers
	int 		m_Crush;
	bool		m_Hexencrush;
	bool		m_CrushSlowdown = false;	// [Doruk-Aksoy] slows to an eighth of a unit once it crushes; the server's alone
	int			m_Silent;
	int 		m_Direction;	// 1 = up, 0 = waiting, -1 = down

	// [RH] Need these for BOOM-ish transferring ceilings
	FTextureID	m_Texture;
	int			m_NewSpecial;

	// ID
	int 		m_Tag;
	int 		m_OldDirection;

	// [BC] This is the ceiling's unique network ID.
	int			m_CeilingID;

private:
	DCeiling ();

	friend bool EV_CeilingCrushStop (int tag, bool remove);
	friend bool P_ActivateInStasisCeiling (int tag);

	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- a ceiling; m_Direction 0 is at rest.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	Destroy();
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverCeiling & s, BYTE flags );
protected:
	bool		m_SnapBlocked = false;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverCeilingOwnsPlane (sector_t *sec);
};

bool EV_DoCeiling (DCeiling::ECeiling type, line_t *line,
	int tag, fixed_t speed, fixed_t speed2, fixed_t height,
	int crush, int silent, int change, int crushmode);
bool EV_CeilingCrushStop (int tag, bool remove);
bool P_ActivateInStasisCeiling (int tag);



//
// P_FLOOR
//

class DFloor : public DMovingFloor
{
	DECLARE_CLASS (DFloor, DMovingFloor)
public:
	enum EFloor
	{
		floorLowerToLowest,
		floorLowerToNearest,
		floorLowerToHighest,
		floorLowerByValue,
		floorRaiseByValue,
		floorRaiseToHighest,
		floorRaiseToNearest,
		floorRaiseAndCrush,
		floorRaiseAndCrushDoom,
		floorCrushStop,
		floorLowerInstant,
		floorRaiseInstant,
		floorMoveToValue,
		floorRaiseToLowestCeiling,
		floorRaiseByTexture,

		floorLowerAndChange,
		floorRaiseAndChange,

		floorRaiseToLowest,
		floorRaiseToCeiling,
		floorLowerToLowestCeiling,
		floorLowerByTexture,
		floorLowerToCeiling,
		 
		donutRaise,

		buildStair,
		waitStair,
		resetStair,

		// Not to be used as parameters to EV_DoFloor()
		genFloorChg0,
		genFloorChgT,
		genFloorChg
	};

	// [RH] Changed to use Hexen-ish specials
	enum EStair
	{
		buildUp,
		buildDown
	};

	DFloor (sector_t *sec);

	void Serialize (FArchive &arc);
	void Tick ();

	// [BC] Create this object for this new client entering the game.
	void UpdateToClient( ULONG ulClient );

	// [BC] Make these public so clients can use them.
	void StartFloorSound ();
	void SetFloorChangeType (sector_t *sec, int change);

	// [MGOOOOOO] Lets go of its drawing between tics where it gets to its end in one, and says whether it did.
	bool StopInterpolationIfInstant ();

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	EFloor	GetType( void );
	void	SetType( EFloor Type );

	LONG	GetCrush( void );
	void	SetCrush( LONG lCrush );

	bool	GetHexencrush( void );
	void	SetHexencrush( bool hexencrush );

	fixed_t	GetSpeed( void );
	void	SetSpeed( fixed_t Speed );

	LONG	GetResetCount( void );
	void	SetResetCount( LONG lResetCount );

	fixed_t	GetOrgDist( void );
	void	SetOrgDist( fixed_t OrgDist );

	LONG	GetDirection( void );
	void	SetDirection( LONG lDirection );

	fixed_t	GetFloorDestDist( void );
	void	SetFloorDestDist( fixed_t FloorDestDist );

	int		GetDelay( void );
	void	SetDelay( int Delay );

	int		GetPauseTime( void );
	void	SetPauseTime( int PauseTime );

	int		GetStepTime( void );
	void	SetStepTime( int StepTime );

	int		GetPerStepTime( void );
	void	SetPerStepTime( int PerStepTime );

protected:
	EFloor	 	m_Type;
	int 		m_Crush;
	bool		m_Hexencrush;
	int 		m_Direction;
	int 		m_NewSpecial;
	FTextureID	m_Texture;
	fixed_t 	m_FloorDestDist;
	fixed_t 	m_Speed;

	// [RH] New parameters used to reset and delay stairs
	int			m_ResetCount;
	fixed_t		m_OrgDist;	// [Doruk-Aksoy] whole since SAVEVER 4553, where an int wrapped past 32768 units
	int			m_Delay;
	int			m_PauseTime;
	int			m_StepTime;
	int			m_PerStepTime;

	// [BC] This is the floor's unique network ID.
	int			m_FloorID;

	friend bool EV_BuildStairs (int tag, DFloor::EStair type, line_t *line,
		fixed_t stairsize, fixed_t speed, int delay, int reset, int igntxt,
		int usespecials);
	friend bool EV_DoFloor (DFloor::EFloor floortype, line_t *line, int tag,
		fixed_t speed, fixed_t height, int crush, int change, bool hexencrush, bool hereticlower);
	friend bool EV_FloorCrushStop (int tag, line_t *line);
	friend bool EV_DoDonut (int tag, line_t *line, fixed_t pillarspeed, fixed_t slimespeed);
private:
	DFloor ();

	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- a floor. At rest is m_Direction 0,
	// and SNAPMVF_STAIR the stairs.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	Destroy();
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverFloor & s, BYTE flags );
protected:
	bool		m_SnapBlocked = false;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverFloorOwnsPlane (sector_t *sec);
};

bool EV_BuildStairs (int tag, DFloor::EStair type, line_t *line,
	fixed_t stairsize, fixed_t speed, int delay, int reset, int igntxt,
	int usespecials);
bool EV_DoFloor (DFloor::EFloor floortype, line_t *line, int tag,
	fixed_t speed, fixed_t height, int crush, int change, bool hexencrush, bool hereticlower=false);
bool EV_FloorCrushStop (int tag, line_t *line);
// [Doruk-Aksoy] features/line-specials: stop any mover on a sector's floor or ceiling, and UZDoom's Floor_Stop and Ceiling_Stop.
void P_StopSectorMover (sector_t *sec, bool ceiling);
bool EV_StopFloor (int tag, line_t *line);
bool EV_StopCeiling (int tag, line_t *line);
bool EV_DoDonut (int tag, line_t *line, fixed_t pillarspeed, fixed_t slimespeed);

class DElevator : public DMover
{
	DECLARE_CLASS (DElevator, DMover)
	HAS_OBJECT_POINTERS
public:
	enum EElevator
	{
		elevateUp,
		elevateDown,
		elevateCurrent,
		// [RH] For FloorAndCeiling_Raise/Lower
		elevateRaise,
		elevateLower
	};

	DElevator (sector_t *sec);

	void Destroy();
	void Serialize (FArchive &arc);
	void Tick ();

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );

	// [BC] No longer protected so clients can call it.
	void StartFloorSound ();

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	void	SetType( EElevator Type );
	void	SetSpeed( LONG lSpeed );
	void	SetDirection( LONG lDirection );
	// [rc4l] features/quake-movement: as DPlat above -- setters existed, getters did not.
	int		GetDirection( void ) const { return m_Direction; }
	fixed_t	GetSpeed( void ) const { return m_Speed; }
	void	SetFloorDestDist( LONG lDestDist );
	void	SetCeilingDestDist( LONG lDestDist );

protected:
	EElevator	m_Type;
	int			m_Direction;
	fixed_t		m_FloorDestDist;
	fixed_t		m_CeilingDestDist;
	fixed_t		m_Speed;
	TObjPtr<DInterpolation> m_Interp_Ceiling;
	TObjPtr<DInterpolation> m_Interp_Floor;

	// [BC] This is the elevator's unique network ID.
	int			m_ElevatorID;

	friend bool EV_DoElevator (line_t *line, DElevator::EElevator type, fixed_t speed,
		fixed_t height, int tag);
private:
	DElevator ();

	// [Kaori-Chani] features/net-snapshot: into the capture table from Tick and Destroy,
	// and back out of one record -- an elevator, which moves both planes.
	// The record struct is named through an elaborated specifier so that this header needs
	// no include from the module. Defaulted; step 3's hooks are what will set them.
public:
	void	SnapCapture( bool bGone = false );
	void	SnapApply( const struct SnapMoverElevator & s, BYTE flags );
protected:
	bool		m_SnapBlocked = false;
	bool		m_SnapSeen = false;
private:
	friend bool zx::netsnapshot::MoverElevatorOwnsPlane (sector_t *sec);
};

bool EV_DoElevator (line_t *line, DElevator::EElevator type, fixed_t speed,
	fixed_t height, int tag);

class DWaggleBase : public DMover
{
	DECLARE_CLASS (DWaggleBase, DMover)
	HAS_OBJECT_POINTERS
public:
	DWaggleBase (sector_t *sec);

	void Serialize (FArchive &arc);

	// [BC] Create this object for this new client entering the game.
	void	UpdateToClient( ULONG ulClient );

	// [BC] Access function(s).
	LONG	GetID( void );
	void	SetID( LONG lID );

	void	SetOriginalDistance( LONG lOriginalDistance );
	void	SetAccumulator( LONG lAccumulator );
	void	SetAccelerationDelta( LONG lAccelerationDelta );
	void	SetTargetScale( LONG lTargetScale );
	void	SetScale( LONG lScale );
	void	SetScaleDelta( LONG lScaleDelta );
	void	SetTicker( LONG lTicker );
	void	SetState( LONG lState );

protected:
	fixed_t m_OriginalDist;
	fixed_t m_Accumulator;
	fixed_t m_AccDelta;
	fixed_t m_TargetScale;
	fixed_t m_Scale;
	fixed_t m_ScaleDelta;
	int m_Ticker;
	int m_State;
	TObjPtr<DInterpolation> m_Interpolation;

	// [BC] This is the waggle's unique network ID.
	int			m_WaggleID;

	friend bool EV_StartWaggle (int tag, line_t *line, int height, int speed,
		int offset, int timer, bool ceiling);

	void DoWaggle (bool ceiling);
	// [BB] Changed Destroy to public, so that it can be called in cl_main.cpp.
public:
	void Destroy();
	// [Kaori-Chani] features/net-snapshot: DoWaggle's last plane write, named so that a
	// client destroying a waggle by record can make the same write.
	void EndPlane();
protected:
	DWaggleBase ();
};

bool EV_StartWaggle (int tag, line_t *line, int height, int speed,
	int offset, int timer, bool ceiling);

class DFloorWaggle : public DWaggleBase
{
	DECLARE_CLASS (DFloorWaggle, DWaggleBase)
public:
	DFloorWaggle (sector_t *sec);
	void Tick ();
private:
	DFloorWaggle ();
};

class DCeilingWaggle : public DWaggleBase
{
	DECLARE_CLASS (DCeilingWaggle, DWaggleBase)
public:
	DCeilingWaggle (sector_t *sec);
	void Tick ();
private:
	DCeilingWaggle ();
};

//jff 3/15/98 pure texture/type change for better generalized support
enum EChange
{
	trigChangeOnly,
	numChangeOnly,
};

bool EV_DoChange (line_t *line, EChange changetype, int tag);



//
// P_TELEPT
//
bool P_Teleport (AActor *thing, fixed_t x, fixed_t y, fixed_t z, angle_t angle, bool useFog, bool sourceFog, bool keepOrientation, bool haltVelocity = true, bool keepHeight = false);
bool EV_Teleport (int tid, int tag, line_t *line, int side, AActor *thing, bool fog, bool sourceFog, bool keepOrientation, bool haltVelocity = true, bool keepHeight = false);
bool EV_SilentLineTeleport (line_t *line, int side, AActor *thing, int id, INTBOOL reverse);
bool EV_TeleportOther (int other_tid, int dest_tid, bool fog);
bool EV_TeleportGroup (int group_tid, AActor *victim, int source_tid, int dest_tid, bool moveSource, bool fog);
bool EV_TeleportSector (int tag, int source_tid, int dest_tid, bool fog, int group_tid);


//
// [RH] ACS (see also p_acs.h)
//

#define ACS_BACKSIDE		1
#define ACS_ALWAYS			2
#define ACS_WANTRESULT		4
#define ACS_NET				8

int  P_StartScript (AActor *who, line_t *where, int script, const char *map, const int *args, int argcount, int flags);
void P_SuspendScript (int script, const char *map);
void P_TerminateScript (int script, const char *map);
void P_DoDeferedScripts (void);

//
// [RH] p_quake.c
//
// [rc4l] uzdoom@7050d0322
// [Doruk-Aksoy] uzdoom@62afe5f0a9's arguments past the wave speeds, at its defaults (features/quake).
bool P_StartQuakeXYZ(AActor *activator, int tid, double intensityX, double intensityY, double intensityZ, int duration, double damrad, double tremrad, FSoundID quakesfx, int flags,
	double waveSpeedX = 0, double waveSpeedY = 0, double waveSpeedZ = 0, double falloff = 0, int highpoint = 0, double rollIntensity = 0, double rollWave = 0,
	double damageMultiplier = 1.0, double thrustMultiplier = 0.5, int damage = 0);
bool P_StartQuake (AActor *activator, int tid, double intensity, int duration, double damrad, double tremrad, FSoundID quakesfx);

// [BC] Prototypes dealing with network IDs for movers.
DDoor		*P_GetDoorByID( LONG lID );
DPlat		*P_GetPlatByID( LONG lID );
DFloor		*P_GetFloorByID( LONG lID );
DElevator	*P_GetElevatorByID( LONG lID );
DWaggleBase	*P_GetWaggleByID( LONG lID );
DPillar		*P_GetPillarByID( LONG lID );
DCeiling	*P_GetCeilingByID( LONG lID );

LONG		P_GetFirstFreeDoorID( void );
LONG		P_GetFirstFreePlatID( void );
LONG		P_GetFirstFreeFloorID( void );
LONG		P_GetFirstFreeElevatorID( void );
LONG		P_GetFirstFreeWaggleID( void );
LONG		P_GetFirstFreePillarID( void );
LONG		P_GetFirstFreeCeilingID( void );

#endif
