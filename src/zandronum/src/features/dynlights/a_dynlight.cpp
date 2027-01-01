/*
** a_dynlight.cpp
** Implements actors representing dynamic lights (hardware independent)
**
**---------------------------------------------------------------------------
** Copyright 2003 Timothy Stump
** Copyright 2005 Christoph Oelckers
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
** 4. Full disclosure of the entire project's source code, except for third
**    party libraries is mandatory. (NOTE: This clause is non-negotiable!)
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

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "templates.h"
#include "m_random.h"
#include "p_local.h"
#include "features/portals/portals.h"
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] lights past linked portals
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "c_dispatch.h"
#include "g_level.h"
#include "thingdef/thingdef.h"
#include "i_system.h"
#include "v_video.h"   // [Doruk-Aksoy] V_GetColor, for a map light's named colour
#include "templates.h"

// [BB] New #includes.
#include "network.h"

#include "features/dynlights/dynlight.h"
#include "features/materials/spriteframe.h"   // [rc4l] gl_GetSpriteFrame, for the light list's frame names
#include "features/dynlights/computation/nodeindex_compute.h"   // [rc4l] a relinking light's nodes by what they link to
#include "features/dynlights/computation/samelinks_compute.h"   // [Doruk-Aksoy] a relink that would change no link skipped
#include "features/dynlights/computation/spotlight_compute.h"   // [Doruk-Aksoy] a map spot's colour and cone out of its args
#include "features/dynlights/computation/lightheight_compute.h"   // [Doruk-Aksoy] a light kept off its floor and ceiling
#include "features/dynlights/computation/sectorlight_compute.h"   // [Doruk-Aksoy] a sector light's radius, as UZDoom gives it
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"   // [MGOOOOOO] ShownFlagWord, for a light carried by a snapshot mirror
#include "features/net-snapshot/computation/flags_compute.h"   // [MGOOOOOO] SNAPFW_FLAGS5
#include "features/dynlights/computation/linkradius_compute.h"   // [Doruk-Aksoy] ComputeLinkRadius
#include "features/dynlights/computation/lightslot_compute.h"   // [Doruk-Aksoy] the slots the render copy's light lists name lights by
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] how many relinks a tic, how many changed nothing, and what the walk costs of them

EXTERN_CVAR (Float, r_lights_size);
EXTERN_CVAR (Bool, r_lights_additive);
EXTERN_CVAR(Int, vid_renderer)

static zx::dynlights::LightLinkListener g_lightLinked = NULL;	// [Doruk-Aksoy] told of each list a light joins or leaves
void zx::dynlights::SetLightLinkListener(LightLinkListener listener) { g_lightLinked = listener; }


//==========================================================================
//
//==========================================================================
DEFINE_CLASS_PROPERTY(type, S, DynamicLight)
{
	PROP_STRING_PARM(str, 0);
	static const char * ltype_names[]={
		"Point","Pulse","Flicker","Sector","RandomFlicker", "ColorPulse", "ColorFlicker", "RandomColorFlicker", NULL};

	static const int ltype_values[]={
		PointLight, PulseLight, FlickerLight, SectorLight, RandomFlickerLight, ColorPulseLight, ColorFlickerLight, RandomColorFlickerLight };

	int style = MatchString(str, ltype_names);
	if (style < 0) I_Error("Unknown light type '%s'", str);
	defaults->lighttype = ltype_values[style];
}

//==========================================================================
//
// Actor classes
//
// For flexibility all functionality has been packed into a single class
// which is controlled by flags
//
//==========================================================================
IMPLEMENT_CLASS (ADynamicLight)
IMPLEMENT_CLASS (AVavoomLight)
IMPLEMENT_CLASS (AVavoomLightWhite)
IMPLEMENT_CLASS (AVavoomLightColor)

void AVavoomLight::BeginPlay ()
{
	// This must not call Super::BeginPlay!
	ChangeStatNum(STAT_DLIGHT);
	if (Sector) z -= Sector->floorplane.ZatPoint(x, y);
	lighttype = PointLight;
}

void AVavoomLightWhite::BeginPlay ()
{
	m_intensity[0] = args[0] * 4;
	args[LIGHT_RED] = 128;
	args[LIGHT_GREEN] = 128;
	args[LIGHT_BLUE] = 128;

	Super::BeginPlay();
}

void AVavoomLightColor::BeginPlay ()
{
	int l_args[5];
	memcpy(l_args, args, sizeof(l_args));
	memset(args, 0, sizeof(args));
	m_intensity[0] = l_args[0] * 4;
	args[LIGHT_RED] = l_args[1] >> 1;
	args[LIGHT_GREEN] = l_args[2] >> 1;
	args[LIGHT_BLUE] = l_args[3] >> 1;

	Super::BeginPlay();
}

static FCRandom randLight;	// [Doruk-Aksoy] uzdoom@3ea5be1ea7: a client stream

//==========================================================================
//
// Base class
//
//==========================================================================

//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::Serialize(FArchive &arc)
{
	Super::Serialize (arc);
	arc << lightflags << lighttype;
	arc << m_tickCount << m_currentIntensity;
	arc << m_intensity[0] << m_intensity[1];
	// [Doruk-Aksoy] SAVEVER 4532: a map spot's cone, which BeginPlay took out of the args it then overwrote with the colour.
	if (SaveVersion >= 4532) arc << spotInner << spotOuter;

	if (lighttype == PulseLight) arc << m_lastUpdate << m_cycler;
	if (arc.IsLoading()) LinkLight();

}


//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::BeginPlay()
{
	//Super::BeginPlay();
	ChangeStatNum(STAT_DLIGHT);

	m_intensity[0] = args[LIGHT_INTENSITY];
	m_intensity[1] = args[LIGHT_SECONDARY_INTENSITY];
	// [Doruk-Aksoy] uzdoom@6aaf5df6 P_SpawnMapThing: a UDMF arg0str (left in arg0 as a negative name) names the colour, a spot packs it into arg0, and a spot's cone is arg1 and arg2.
	const int named = args[0] < 0 ? V_GetColor(NULL, FName(ENamedName(-args[0])).GetChars()) & 0xffffff : -1;
	if (named >= 0 || IsSpot())
	{
		const zx::dynlights::MapLightArgs light = zx::dynlights::ComputeMapLightArgs(args[0], args[1], args[2], IsSpot(), named);
		args[LIGHT_RED] = light.red;
		args[LIGHT_GREEN] = light.green;
		args[LIGHT_BLUE] = light.blue;
		spotInner = light.inner;
		spotOuter = light.outer;
	}
}

//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::PostBeginPlay()
{
	Super::PostBeginPlay();
	
	if (!(SpawnFlags & MTF_DORMANT))
	{
		Activate (NULL);
	}

	subsector = R_PointInSubsector(x,y);
}


//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::Activate(AActor *activator)
{
	// [BB] The server never displays dynamic light, so just keep them deactivated.
	if ( zx::net::IsServer() )
	{
		flags2 |= MF2_DORMANT;
		return;
	}

	//Super::Activate(activator);
	flags2&=~MF2_DORMANT;	

	m_currentIntensity = float(m_intensity[0]);
	m_tickCount = 0;

	if (lighttype == PulseLight)
	{
		float pulseTime = ANGLE2FLOAT(this->angle) / TICRATE;
		
		m_lastUpdate = level.maptime;
		m_cycler.SetParams(float(m_intensity[1]), float(m_intensity[0]), pulseTime);
		m_cycler.ShouldCycle(true);
		m_cycler.SetCycleType(CYCLE_Sin);
		m_currentIntensity = m_cycler.GetVal();	// [Doruk-Aksoy] no byte cast, which wrapped a size past 255 (UZDoom keeps the float)
	}
}


//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::Deactivate(AActor *activator)
{
	//Super::Deactivate(activator);
	flags2|=MF2_DORMANT;	
}


//==========================================================================
//
//
//
//==========================================================================
void ADynamicLight::Tick()
{
	if (vid_renderer == 0)
	{
		return;
	}
	if (IsOwned())
	{
		if (!target || !target->state)
		{
			this->Destroy();
			return;
		}
		if (target->flags & MF_UNMORPHED) return;
	}

	// Don't bother if the light won't be shown
	if (!IsActive()) return;

	// I am doing this with a type field so that I can dynamically alter the type of light
	// without having to create or maintain multiple objects.
	switch(lighttype)
	{
	case PulseLight:
	{
		float diff = (level.maptime - m_lastUpdate) / (float)TICRATE;
		
		m_lastUpdate = level.maptime;
		m_cycler.Update(diff);
		m_currentIntensity = m_cycler.GetVal();
		break;
	}

	case FlickerLight:
	{
		BYTE rnd = randLight();
		float pct = ANGLE2FLOAT(angle)/360.f;
		
		m_currentIntensity = float(m_intensity[rnd >= pct * 255]);
		break;
	}

	case RandomFlickerLight:
	{
		int flickerRange = m_intensity[1] - m_intensity[0];
		float amt = randLight() / 255.f;
		
		m_tickCount++;
		
		if (m_tickCount > ANGLE2FLOAT(angle))
		{
			m_currentIntensity = float(m_intensity[0] + (amt * flickerRange));
			m_tickCount = 0;
		}
		break;
	}

#if 0
	// These need some more work elsewhere
	case ColorFlickerLight:
	{
		BYTE rnd = randLight();
		float pct = ANGLE2FLOAT(angle)/360.f;
		
		m_currentIntensity = m_intensity[rnd >= pct * 255];
		break;
	}

	case RandomColorFlickerLight:
	{
		int flickerRange = m_intensity[1] - m_intensity[0];
		float amt = randLight() / 255.f;
		
		m_tickCount++;
		
		if (m_tickCount > ANGLE2FLOAT(angle))
		{
			m_currentIntensity = m_intensity[0] + (amt * flickerRange);
			m_tickCount = 0;
		}
		break;
	}
#endif

	case SectorLight:
		m_currentIntensity = zx::dynlights::ComputeSectorLightRadius(args[LIGHT_SCALE], Sector->lightlevel);
		break;

	case PointLight:
		m_currentIntensity = float(m_intensity[0]);
		break;
	}

	UpdateLocation();
}




//==========================================================================
//
//
//
// [Doruk-Aksoy] Map units a light attached to a moving actor travels before the surfaces it may touch are found again, 0 for every move.
CVAR(Int, fua_light_relink_slack, 16, CVAR_ARCHIVE)

//==========================================================================
void ADynamicLight::UpdateLocation()
{
	fixed_t oldx=x;
	fixed_t oldy=y;
	fixed_t oldradius=radius;
	float intensity;

	if (IsActive())
	{
		if (target)
		{
			angle_t angle = target->angle>>ANGLETOFINESHIFT;
			fixed_t besideX = target->x + FixedMul(m_offX, finecosine[angle]) + FixedMul(m_offZ, finesine[angle]);
			fixed_t besideY = target->y + FixedMul(m_offX, finesine[angle]) - FixedMul(m_offZ, finecosine[angle]);
			P_PortalOffset(target->x, target->y, besideX, besideY);
			PrevX = x = besideX;
			PrevY = y = besideY;
			z = target->z + m_offY + target->GetBobOffset();
			// [Doruk-Aksoy] uzdoom@7ab7fc9a: kept 5 off its carrier's floor and ceiling, where an attenuated light would light neither.
			PrevZ = z = fixed_t::FromRaw(zx::dynlights::ComputeLightZ(z.Raw(), target->floorz.Raw(), target->ceilingz.Raw(),
				(5 * FRACUNIT).Raw(), (zx::netsnapshot::ShownFlagWord(target, zx::netsnapshot::SNAPFW_FLAGS5) & MF5_NOINTERACTION) != 0));
			// [Doruk-Aksoy] Most updates find the light where the last lookup put it, whose subsector the BSP would find again.
			if (!zx::dynlights::ComputeLightKeepsSubsector(m_subsectorAt, x.Raw(), y.Raw(), subsector))
			{
				subsector = R_PointInSubsector(x, y);
				m_subsectorAt = zx::dynlights::LightSpot{ x.Raw(), y.Raw(), subsector };
			}
			Sector = subsector->sector;
		}
		else
		{
			// [Doruk-Aksoy] A map light is its own carrier, kept off its own floor and ceiling as UZDoom's is.
			PrevZ = z = fixed_t::FromRaw(zx::dynlights::ComputeLightZ(z.Raw(), floorz.Raw(), ceilingz.Raw(),
				(5 * FRACUNIT).Raw(), (flags5 & MF5_NOINTERACTION) != 0));
		}


		// The radius being used here is always the maximum possible with the
		// current settings. This avoids constant relinking of flickering lights
		// [rc4l] ...and of pulsing ones, as later GZDoom does: a pulse relinked every tic it grew or shrank, 18 lights touching 77 subsectors each a tic on Sunder MAP14, while both renderers light by the current radius (GetRadius) and stop at it.

		if (lighttype == FlickerLight || lighttype == RandomFlickerLight || lighttype == PulseLight) 
		{
			intensity = float(MAX(m_intensity[0], m_intensity[1]));
		}
		else
		{
			intensity = m_currentIntensity;
		}

		// [AK] Take care of r_lights_size and ZADF_FORCE_VIDEO_DEFAULTS.
		OVERRIDE_LIGHTS_SIZE_IF_NECESSARY

		// [Doruk-Aksoy] Kept while the light shrinks a little, at r_lights_size 1 or more, where a surface past the drawn radius takes none of it.
		const float size = r_lights_size;
		const fixed_t wanted = FLOAT2FIXED(intensity * 2.0f * size);
		radius = fixed_t::FromRaw(zx::dynlights::ComputeLinkRadius(wanted.Raw(), oldradius.Raw(), size >= 1.f, zx::dynlights::kLinkShrinkPercent));

		// [Doruk-Aksoy] A light that moved less than fua_light_relink_slack units from its last relink keeps the surfaces that relink found, which differ at most at the faint edge of its reach.
		const bool moved = x!=oldx || y!=oldy;
		if (radius!=oldradius || (moved && !zx::dynlights::ComputeLightKeepsLinks(m_linkedAt, x.Raw(), y.Raw(), int64_t(fua_light_relink_slack) << FRACBITS)))
		{
			//Update the light lists
			LinkLight();
		}
		else if (moved)
		{
			ZX_COUNT("lights/relinks_kept", "relinks", 1);
		}
	}
}


//==========================================================================
//
//
//
//==========================================================================

void ADynamicLight::SetOrigin(fixed_t x, fixed_t y, fixed_t z)
{
	Super::SetOrigin(x, y, z);
	LinkLight();
}

//==========================================================================
//
//
//
//==========================================================================

void ADynamicLight::SetOffset(fixed_t x, fixed_t y, fixed_t z)
{
	m_offX = x;
	m_offY = y;
	m_offZ = z;
	// [Doruk-Aksoy] No UpdateLocation here: a light ticks after its carrier (STAT_DLIGHT), which places it once where the carrier ended the tic.
}


//==========================================================================
//
// The target pointer in dynamic lights should never be substituted unless 
// notOld is NULL (which indicates that the object was destroyed by force.)
//
//==========================================================================
size_t ADynamicLight::PointerSubstitution (DObject *old, DObject *notOld)
{
	AActor *saved_target = target;
	size_t ret = Super::PointerSubstitution(old, notOld);
	if (notOld != NULL) target = saved_target;
	return ret;
}

//=============================================================================
//
// These have been copied from the secnode code and modified for the light links
//
// P_AddSecnode() searches the current list to see if this sector is
// already there. If not, it adds a sector node at the head of the list of
// sectors this object appears in. This is called when creating a list of
// nodes that will get linked in later. Returns a pointer to the new node.
//
//=============================================================================

// [rc4l] The relinking light's nodes by target, built by LinkLight: walking the light's list for each target made a relink of a light touching n of them n*n, half of a Sunder MAP14 tic.
static zx::dynlights::PointerIndex g_linkIndex;

// [Doruk-Aksoy] What a relink's walk reached, in walk order, linked only once it is known to differ from the last relink's: the list a target joins, its list head and itself.
namespace {
enum LinkKind { kLinkSubsector, kLinkSector, kLinkSide };
struct ReachedTarget { LinkKind kind; FLightNode **thread; void *linkto; };
std::vector<ReachedTarget> g_reached;
const void *TargetOf(const ReachedTarget &t) { return t.linkto; }
}

// [Doruk-Aksoy] Nodes relinks dropped, which the next relinks take before the heap: a relink on Complex Doom's crowd made and freed some 2,400 a tic.
static FLightNode *g_freeLightNodes = NULL;

static FLightNode *NewLightNode()
{
	FLightNode *node = g_freeLightNodes;
	if (node == NULL)
		return new FLightNode;
	g_freeLightNodes = node->nextTarget;
	return node;
}

// [Doruk-Aksoy] Never destroyed, since the last lights are freed as the engine exits.
static zx::dynlights::SlotPool &LightSlotPool()
{
	static zx::dynlights::SlotPool &pool = *new zx::dynlights::SlotPool;
	return pool;
}

zx::dynlights::LightSlot::LightSlot() : at(ComputeTakeSlot(LightSlotPool())) {}
zx::dynlights::LightSlot::~LightSlot() { ComputeGiveSlot(LightSlotPool(), at); }

static void FreeLightNode(FLightNode *node)
{
	node->nextTarget = g_freeLightNodes;
	g_freeLightNodes = node;
}

void zx::dynlights::FreeLightNodePool()
{
	while (g_freeLightNodes != NULL)
	{
		FLightNode *next = g_freeLightNodes->nextTarget;
		delete g_freeLightNodes;
		g_freeLightNodes = next;
	}
}

// [Doruk-Aksoy] reached is the node for linkto the first time this relink reaches it, NULL for a second reach of the same target.
FLightNode * AddLightNode(FLightNode ** thread, void * linkto, ADynamicLight * light, FLightNode *& nextnode, FLightNode *& reached)
{
	FLightNode * node;

	node = (FLightNode *)zx::dynlights::ComputePointerIndexFind(g_linkIndex, linkto);
	if (node != NULL)   // Already have a node for this sector?
	{
		reached = (node->lightsource == light) ? NULL : node;
		node->lightsource = light; // Yes. Setting m_thing says 'keep it'.
		return(nextnode);
	}

	// Couldn't find an existing node for this sector. Add one at the head
	// of the list.

	node = NewLightNode();
	reached = node;
	
	node->targ = linkto;
	node->lightsource = light; 

	node->prevTarget = &nextnode; 
	node->nextTarget = nextnode;

	if (nextnode) nextnode->prevTarget = &node->nextTarget;
	
	// Add new node at head of sector thread starting at s->touching_thinglist
	
	node->prevLight = thread;  	
	node->nextLight = *thread; 
	if (node->nextLight) node->nextLight->prevLight=&node->nextLight;
	*thread = node;
	if (g_lightLinked != NULL) g_lightLinked(linkto);
	// [rc4l] A sidedef two linedefs share is reached twice in one relink, and the second time must find this node as the list walk did.
	zx::dynlights::ComputePointerIndexPut(g_linkIndex, linkto, node);
	return(node);
}


//=============================================================================
//
// P_DelSecnode() deletes a sector node from the list of
// sectors this object appears in. Returns a pointer to the next node
// on the linked list, or NULL.
//
//=============================================================================

static FLightNode * DeleteLightNode(FLightNode * node)
{
	FLightNode * tn;  // next node on thing thread
	
	if (node)
    {
		
		*node->prevTarget = node->nextTarget;
		if (node->nextTarget) node->nextTarget->prevTarget=node->prevTarget;

		*node->prevLight = node->nextLight;
		if (node->nextLight) node->nextLight->prevLight=node->prevLight;
		if (g_lightLinked != NULL) g_lightLinked(node->targ);
		
		// Return this node to the freelist
		tn=node->nextTarget;
		FreeLightNode(node);
		return(tn);
    }
	return(NULL);
}                             // phares 3/13/98



//==========================================================================
//
// Gets the light's distance to a line
//
//==========================================================================

float ADynamicLight::DistToSeg(seg_t *seg, const fixedvec2 &at)
{
   float u, px, py;

   float seg_dx = FIXED2FLOAT(seg->v2->x - seg->v1->x);
   float seg_dy = FIXED2FLOAT(seg->v2->y - seg->v1->y);
   float seg_length_sq = seg_dx * seg_dx + seg_dy * seg_dy;

   u = (  FIXED2FLOAT(at.x - seg->v1->x) * seg_dx + FIXED2FLOAT(at.y - seg->v1->y) * seg_dy) / seg_length_sq;
   if (u < 0.f) u = 0.f; // clamp the test point to the line segment
   if (u > 1.f) u = 1.f;

   px = FIXED2FLOAT(seg->v1->x) + (u * seg_dx);
   py = FIXED2FLOAT(seg->v1->y) + (u * seg_dy);

   px -= FIXED2FLOAT(at.x);
   py -= FIXED2FLOAT(at.y);

   return (px*px) + (py*py);
}


// [Doruk-Aksoy] UZDoom's CollectWithinRadius past linked portals: where a light goes on in another group, walked once the group before it is done.
namespace {
struct LightWayOn { subsector_t *sub; int group; };
std::vector<LightWayOn> g_waysOn;

void NoteWayOn(fixed_t x, fixed_t y, int group)
{
	subsector_t *const sub = R_PointInSubsector(x, y);
	if (sub->validcount != ::validcount) g_waysOn.push_back(LightWayOn{ sub, group });
}
}

static bool g_lookOn = false;	// [Doruk-Aksoy] whether the light being linked may reach a linked portal

// [Doruk-Aksoy] The linked lines and planes of a subsector the light reaches through.
void ADynamicLight::CollectWaysOn(const subsector_t *subSec, const fixedvec2 &at, float radius)
{
	for (unsigned int i = 0; i < subSec->numlines; i++)
	{
		seg_t *const seg = subSec->firstline + i;
		const line_t *const line = seg->linedef;
		if (line == NULL || seg->sidedef != line->sidedef[0] || P_PointOnLineSide(at.x, at.y, line) != 0) continue;
		const FLinePortal *const portal = P_GetLinePortal(line);
		if (portal == NULL || portal->mType != zx::portaltable::kPorttLinked || DistToSeg(seg, at) > radius) continue;
		// [Doruk-Aksoy] A unit in front of the far line, so the room it opens into is found and not what lies behind it.
		const line_t *const exit = portal->mDestination;
		const double len = MAX(1., FVector2(FIXED2FLOAT(exit->dx), FIXED2FLOAT(exit->dy)).Length());
		NoteWayOn(exit->v1->x + exit->dx / 2 + FLOAT2FIXED(FIXED2DBL(exit->dy) / len), exit->v1->y + exit->dy / 2 - FLOAT2FIXED(FIXED2DBL(exit->dx) / len),
			exit->frontsector->PortalGroup);
	}
	const sector_t *const sec = subSec->sector;
	for (int plane = 0; plane < 2; plane++)
	{
		if (sec->PortalBlocksSight(plane)) continue;
		const fixed_t planez = P_PortalPlaneZ(sec, plane);
		if (plane == sector_t::ceiling ? planez >= z + this->radius : planez <= z - this->radius) continue;
		// [Doruk-Aksoy] The room past the plane is entered over the subsector's middle.
		fixedvec2 mid = P_PlaneDisplacement(sec, plane);
		for (unsigned int i = 0; i < subSec->numlines; i++)
		{
			mid.x += subSec->firstline[i].v1->x / int(subSec->numlines);
			mid.y += subSec->firstline[i].v1->y / int(subSec->numlines);
		}
		NoteWayOn(mid.x, mid.y, P_GroupPastPlane(sec, plane));
	}
}

//==========================================================================
//
// Collect all touched sidedefs and subsectors
// to sidedefs and sector parts.
//
//==========================================================================

void ADynamicLight::CollectWithinRadius(subsector_t *subSec, const fixedvec2 &at, float radius)
{
	if (!subSec) return;

	subSec->validcount = ::validcount;

	g_reached.push_back(ReachedTarget{ kLinkSubsector, &subSec->lighthead, subSec });
	if (subSec->sector->validcount != ::validcount)
	{
		g_reached.push_back(ReachedTarget{ kLinkSector, &subSec->render_sector->lighthead, subSec->sector });
		subSec->sector->validcount = ::validcount;
	}

	for (unsigned int i = 0; i < subSec->numlines; i++)
	{
		seg_t * seg = subSec->firstline + i;

		if (seg->sidedef && seg->linedef && seg->linedef->validcount!=::validcount)
		{
			// light is in front of the seg
			if (DMulScale32 (at.y-seg->v1->y, seg->v2->x-seg->v1->x, seg->v1->x-at.x, seg->v2->y-seg->v1->y) <=0)
			{
				seg->linedef->validcount=validcount;
				g_reached.push_back(ReachedTarget{ kLinkSide, &seg->sidedef->lighthead, seg->sidedef });
			}
		}

		seg_t *partner = seg->PartnerSeg;
		if (partner)
		{
			subsector_t *sub = partner->Subsector;
			if (sub != NULL && sub->validcount!=::validcount)
			{
				// check distance from x/y to seg and if within radius add opposing subsector (lather/rinse/repeat)
				if (DistToSeg(seg, at) <= radius)
				{
					CollectWithinRadius(sub, at, radius);
				}
			}
		}
	}
	if (g_lookOn) CollectWaysOn(subSec, at, radius);
}

//==========================================================================
//
// Link the light into the world
//
//==========================================================================

void ADynamicLight::LinkLight()
{
	m_linkedAt = zx::dynlights::LinkSpot{ x.Raw(), y.Raw(), true };
	ZX_ZONE("lights/link");
	ZX_COUNT("lights/relinks", "relinks", 1);
	// [Doruk-Aksoy] The walk first, which links nothing itself and reads no node, so what it reached can be held to the last relink's.
	g_reached.clear();
	rcFar.clear();
	if (radius>0)
	{
		// passing in radius*radius allows us to do a distance check without any calls to sqrtf
		subsector_t * subSec = R_PointInSubsector(x, y);
		if (subSec)
		{
			float fradius = FIXED2FLOAT(radius);
			::validcount++;
			ZX_ZONE("lights/link_walk");
			const fixedvec2 here = { x, y };
			rcGroup = subSec->sector->PortalGroup;
			g_lookOn = P_LinkedNear(subSec->sector, x, y, radius);
			CollectWithinRadius(subSec, here, fradius*fradius);
			// [Doruk-Aksoy] Each group past a linked portal from where it sees the light, more ways found as they go.
			for (size_t i = 0; i < g_waysOn.size(); i++)
			{
				const LightWayOn way = g_waysOn[i];
				if (way.sub->validcount == ::validcount) continue;
				if (way.group != rcGroup && std::find(rcFar.begin(), rcFar.end(), way.group) == rcFar.end()) rcFar.push_back(way.group);
				const fixedvec2 o = P_GroupOffset(rcGroup, way.group);
				const fixedvec2 there = { x + o.x, y + o.y };
				CollectWithinRadius(way.sub, there, fradius*fradius);
			}
			g_waysOn.clear();
		}
	}
	// [Doruk-Aksoy] The very targets of the last relink in its order have their nodes already, so marking, linking and sweeping would change nothing (lights/relinks_same).
	if (zx::dynlights::ComputeSameLinks(rcLinked, g_reached, TargetOf))
	{
		ZX_COUNT("lights/relinks_same", "relinks", 1);
		return;
	}
	// mark the old light nodes
	// [rc4l] ...and index them by target for AddLightNode; a side, a subsector and a sector are never the same object, so one index serves all three lists.
	// [Doruk-Aksoy] Read from rcNodes, which holds every node of the three lists, rather than chasing each list.
	zx::dynlights::ComputePointerIndexReset(g_linkIndex, 64);
	for (FLightNode *node : rcNodes)
	{
		node->lightsource = NULL;
		zx::dynlights::ComputePointerIndexPut(g_linkIndex, node->targ, node);
	}

	// [Doruk-Aksoy] Linked in walk order, as the walk itself linked them before, each node kept or made listed once for the next relink.
	static std::vector<FLightNode *> s_nodesNow;
	s_nodesNow.clear();
	for (const ReachedTarget &t : g_reached)
	{
		FLightNode *reached = NULL;
		if (t.kind == kLinkSubsector) touching_subsectors = AddLightNode(t.thread, t.linkto, this, touching_subsectors, reached);
		else if (t.kind == kLinkSector) touching_sector = AddLightNode(t.thread, t.linkto, this, touching_sector, reached);
		else touching_sides = AddLightNode(t.thread, t.linkto, this, touching_sides, reached);
		if (reached != NULL)
			s_nodesNow.push_back(reached);
	}
	zx::dynlights::ComputeKeepLinks(g_reached, TargetOf, rcLinked);
	rcLinkGeneration++;

	// Now delete any nodes that won't be used. These are the ones where
	// m_thing is still NULL.
	// [Doruk-Aksoy] Of the last relink's nodes, which unlinking one at a time leaves the rest of each list in its order.
	for (FLightNode *node : rcNodes)
	{
		if (node->lightsource == NULL)
			DeleteLightNode(node);
	}
	rcNodes.swap(s_nodesNow);
}


//==========================================================================
//
// Deletes the link lists
//
//==========================================================================
void ADynamicLight::UnlinkLight ()
{
	if (owned && target != NULL)
	{
		// Delete reference in owning actor
		for(int c=target->Ext().dynamiclights.Size()-1; c>=0; c--)
		{
			if (target->Ext().dynamiclights[c] == this)
			{
				target->ExtW().dynamiclights.Delete(c);
				break;
			}
		}
	}
	while (touching_sides) touching_sides = DeleteLightNode(touching_sides);
	while (touching_subsectors) touching_subsectors = DeleteLightNode(touching_subsectors);
	while (touching_sector) touching_sector = DeleteLightNode(touching_sector);
	rcLinked.clear();
	rcFar.clear();
	rcNodes.clear();
	rcLinkGeneration++;
}

void ADynamicLight::Destroy()
{
	UnlinkLight();
	Super::Destroy();
}


//==========================================================================
//
// Needed for garbage collection
//
//==========================================================================

size_t AActor::PropagateMark()
{
	// [Doruk-Aksoy] The rare-field block's pointers, its lights and rip ledger among them, and the blockers a walker's memo pools (features/actor-layout, features/chase-trim).
	MarkPooled();
	return Super::PropagateMark();
}



DIAG_ONLY_CCMD(listlights)
{
	int walls, sectors, subsecs;
	int allwalls=0, allsectors=0, allsubsecs = 0;
	int i=0;
	ADynamicLight * dl;
	TThinkerIterator<ADynamicLight> it;

	while ((dl=it.Next()))
	{
		walls=0;
		sectors=0;
		subsecs = 0;
		Printf("%s at (%f, %f, %f), color = 0x%02x%02x%02x, radius = %f ",
			dl->target? dl->target->GetClass()->TypeName.GetChars() : dl->GetClass()->TypeName.GetChars(),
			FIXED2FLOAT(dl->x), FIXED2FLOAT(dl->y), FIXED2FLOAT(dl->z), dl->args[LIGHT_RED], 
			dl->args[LIGHT_GREEN], dl->args[LIGHT_BLUE], FIXED2FLOAT(dl->radius));
		i++;

		if (dl->target)
		{
			FTextureID spr = gl_GetSpriteFrame(dl->target->sprite, dl->target->frame, 0, 0, NULL);
			Printf(", frame = %s ", TexMan[spr]->Name.GetChars());
		}


		FLightNode * node;

		node=dl->touching_sides;

		while (node)
		{
			walls++;
			allwalls++;
			node = node->nextTarget;
		}

		node=dl->touching_subsectors;

		while (node)
		{
			allsubsecs++;
			subsecs++;
			node = node->nextTarget;
		}

		node = dl->touching_sector;

		while (node)
		{
			allsectors++;
			sectors++;
			node = node->nextTarget;
		}
		Printf("- %d walls, %d subsectors, %d sectors\n", walls, subsecs, sectors);

	}
	Printf("%i dynamic lights, %d walls, %d subsectors, %d sectors\n\n\n", i, allwalls, allsubsecs, allsectors);
}

DIAG_ONLY_CCMD(listsublights)
{
	for(int i=0;i<numsubsectors;i++)
	{
		subsector_t *sub = &subsectors[i];
		int lights = 0;

		FLightNode * node = sub->lighthead;
		while (node != NULL)
		{
			lights++;
			node = node->nextLight;
		}

		Printf(PRINT_LOG, "Subsector %d - %d lights\n", i, lights);
	}
}


