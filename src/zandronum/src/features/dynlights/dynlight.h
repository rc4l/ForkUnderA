// [rc4l] The dynamic light actors (GLDEFS' point, pulse, flicker, sector and colour lights), what each touches (FLightNode), and the switches both renderers read; moved here from gl/dynlights/gl_dynlight.h, which includes it.

#ifndef ZX_DYNLIGHT_H
#define ZX_DYNLIGHT_H

#include "c_cvars.h"
#include "actor.h"
#include "doomstat.h"   // [rc4l] zadmflags, for OVERRIDE_LIGHTS_SIZE_IF_NECESSARY
#include "features/dynlights/cycler.h"
#include "features/dynlights/computation/lightspot_compute.h"
#include "features/dynlights/computation/relinkslack_compute.h"
#include <vector>


EXTERN_CVAR(Bool, r_lights)
EXTERN_CVAR(Bool, r_attachedlights)
EXTERN_CVAR(Bool, r_lights_checkside)
EXTERN_CVAR(Float, r_lights_intensity)
EXTERN_CVAR(Float, r_lights_size)
EXTERN_CVAR(Bool, r_light_sprites)
EXTERN_CVAR(Bool, r_light_particles)
EXTERN_CVAR(Bool, r_lights_additive)

class ADynamicLight;
class FArchive;
class FLightDefaults;



enum
{
   LIGHT_RED = 0,
   LIGHT_GREEN = 1,
   LIGHT_BLUE = 2,
   LIGHT_INTENSITY = 3,
   LIGHT_SECONDARY_INTENSITY = 4,
   LIGHT_SCALE = 3,
};

// This is as good as something new - and it can be set directly in the ActorInfo!
#define MF4_SUBTRACTIVE MF4_MISSILEEVENMORE
#define MF4_ADDITIVE MF4_MISSILEMORE
#define MF4_DONTLIGHTSELF MF4_SEESDAGGERS

// [Doruk-Aksoy] ADynamicLight::lightflags, which DECORATE sets as +DYNAMICLIGHT.ATTENUATE as UZDoom's ZScript does.
enum
{
	LF_ATTENUATE = 1,
	LF_SPOT = 2,	// [Doruk-Aksoy] +DYNAMICLIGHT.SPOT or GLDEFS spot: lights only a cone along its aim
	LF_DONTLIGHTACTORS = 4,	// [Doruk-Aksoy] +DYNAMICLIGHT.DONTLIGHTACTORS or GLDEFS dontlightactors: lights walls and flats but no sprite, model or particle
	LF_DONTLIGHTOTHERS = 8,	// [Doruk-Aksoy] +DYNAMICLIGHT.DONTLIGHTOTHERS or GLDEFS dontlightothers: of actors and particles, lights only the actor carrying it
	LF_NOSHADOWMAP = 16,	// [Doruk-Aksoy] +DYNAMICLIGHT.NOSHADOWMAP or GLDEFS noshadowmap, kept though we draw no shadow maps
	LF_DONTLIGHTMAP = 32,	// [Doruk-Aksoy] uzdoom@31fa78d7c9 +DYNAMICLIGHT.DONTLIGHTMAP or GLDEFS dontlightmap: lights actors but no wall or flat
};

enum ELightType
{
	PointLight,
	PulseLight,
	FlickerLight,
	RandomFlickerLight,
	SectorLight,
	SpotLight,
	ColorPulseLight,
	ColorFlickerLight, 
	RandomColorFlickerLight
};


struct FLightNode
{
	FLightNode ** prevTarget;
	FLightNode * nextTarget;
	FLightNode ** prevLight;
	FLightNode * nextLight;
	ADynamicLight * lightsource;
	union
	{
		side_t * targLine;
		subsector_t * targSubsector;
		void * targ;
	};
};


namespace zx { namespace dynlights {
// [Doruk-Aksoy] A small number no other living light has, held from a light's making until its memory goes.
struct LightSlot
{
	LightSlot();
	~LightSlot();
	LightSlot(const LightSlot &) = delete;
	LightSlot &operator=(const LightSlot &) = delete;
	const int at;
};
}}

//
// Base class
//
// [CO] I merged everything together in this one class so that I don't have
// to create and re-create an excessive amount of objects
//

class ADynamicLight : public AActor
{
	DECLARE_CLASS (ADynamicLight, AActor)
public:
	virtual void Tick();
	void Serialize(FArchive &arc);
	BYTE GetRed() const { return args[LIGHT_RED]; }
	BYTE GetGreen() const { return args[LIGHT_GREEN]; }
	BYTE GetBlue() const { return args[LIGHT_BLUE]; }
	float GetIntensity() const { return m_currentIntensity; }
	float GetRadius() const { return (IsActive() ? GetIntensity() * 2.f : 0.f); }
	void LinkLight();
	void UnlinkLight();
	size_t PointerSubstitution (DObject *old, DObject *notOld);

	void BeginPlay();
	virtual void SetOrigin (fixed_t x, fixed_t y, fixed_t z);
	void PostBeginPlay();
	void Destroy();
	void Activate(AActor *activator);
	void Deactivate(AActor *activator);
	void SetOffset(fixed_t x, fixed_t y, fixed_t z);
	void UpdateLocation();
	bool IsOwned() const { return owned; }
	bool IsActive() const { return !(flags2&MF2_DORMANT); }
	bool IsSubtractive() { return !!(flags4&MF4_SUBTRACTIVE); }
	bool IsAdditive() { return !!(flags4&MF4_ADDITIVE); }
	bool IsAttenuated() const { return !!(lightflags & LF_ATTENUATE); }
	bool IsSpot() const { return !!(lightflags & LF_SPOT); }
	bool DontLightActors() const { return !!(lightflags & LF_DONTLIGHTACTORS); }
	bool DontLightOthers() const { return !!(lightflags & LF_DONTLIGHTOTHERS); }
	bool DontLightMap() const { return !!(lightflags & LF_DONTLIGHTMAP); }
	FState *targetState;
	FLightNode * touching_sides;
	FLightNode * touching_subsectors;
	FLightNode * touching_sector;
	zx::dynlights::LightSlot rcSlot;	// [Doruk-Aksoy] features/gamecopy: what the subsectors' kept light lists name it by
	std::vector<const void *> rcLinked;	// [Doruk-Aksoy] what the last relink linked, in walk order, so one that would link the same is skipped
	unsigned int rcLinkGeneration;	// [Doruk-Aksoy] bumped by every relink or unlink that changes its links, so the render copy collects them again only then
	int rcGroup;	// [Doruk-Aksoy] features/portals: the portal group it stood in at the last relink
	std::vector<int> rcFar;	// [Doruk-Aksoy] and the groups past linked portals that relink reached
	std::vector<FLightNode *> rcNodes;	// [Doruk-Aksoy] every node of the three lists, in walk order, which the next relink marks and sweeps without chasing the lists

private:
	// [Doruk-Aksoy] `at` is the light as the walked subsectors' portal group sees it.
	float DistToSeg(seg_t *seg, const fixedvec2 &at);
	void CollectWithinRadius(subsector_t *subSec, const fixedvec2 &at, float radius);
	void CollectWaysOn(const subsector_t *subSec, const fixedvec2 &at, float radius);

protected:
	fixed_t m_offX, m_offY, m_offZ;
	float m_currentIntensity;
	int m_tickCount;
	unsigned int m_lastUpdate;
	FCycler m_cycler;
	subsector_t * subsector;
	zx::dynlights::LightSpot m_subsectorAt;	// [Doruk-Aksoy] the point UpdateLocation last looked subsector up for, and what it found
	zx::dynlights::LinkSpot m_linkedAt;	// [Doruk-Aksoy] where the last relink put the light, which a move within fua_light_relink_slack keeps

public:
	int m_intensity[2];
	BYTE lightflags;
	BYTE lighttype;
	bool owned;
	bool halo;
	BYTE color2[3];
	int bufferindex;
	float scale;
	float lightDefIntensity = 1.f;	// [Doruk-Aksoy] GLDEFS intensity, which multiplies the colour where it is drawn as UZDoom's does.
	float spotInner = 0.f, spotOuter = 0.f;	// [Doruk-Aksoy] a spot's cone in degrees, full light inside the inner and none past the outer.
	bool spotPitchSet = false;	// [Doruk-Aksoy] uzdoom@1dcbe43d95: a spot A_AttachLight attached aims at spotPitch's degrees, not its carrier's pitch.
	float spotPitch = 0.f;
	const FLightDefaults *appliedDef = nullptr;	// [Doruk-Aksoy] the GLDEFS definition last applied to this attached light, which a state change naming it again leaves alone.
	unsigned int appliedSettings = 0;	// [Doruk-Aksoy] the generation of the light settings it was applied under (zx::gldefs::LightSettingsGeneration).

};

class AVavoomLight : public ADynamicLight
{
   DECLARE_CLASS (AVavoomLight, ADynamicLight)
public:
   virtual void BeginPlay();
};

class AVavoomLightWhite : public AVavoomLight
{
   DECLARE_CLASS (AVavoomLightWhite, AVavoomLight)
public:
   virtual void BeginPlay();
};

class AVavoomLightColor : public AVavoomLight
{
   DECLARE_CLASS (AVavoomLightColor, AVavoomLight)
public:
	void BeginPlay();
};


enum
{
	// [Doruk-Aksoy] After actors (STAT_DEFAULT), their movers and scripts, so a light is placed where its carrier ended the tic.
	STAT_DLIGHT=110,
	// [Doruk-Aksoy] Where lights ticked before, which a save made then holds its map lights in.
	STAT_DLIGHT_BEFORE=64
};

namespace zx { namespace dynlights {

// [Doruk-Aksoy] Frees the light nodes relinks kept for reuse, once the level is gone and no light holds one.
void FreeLightNodePool();

// [Doruk-Aksoy] Called with what a light's node links to as it joins or leaves that list; features/gamecopy installs its note here.
typedef void (*LightLinkListener)(const void *target);
void SetLightLinkListener(LightLinkListener listener);

} }

// [AK] Override r_lights_size in the same way as r_fogmode.
#define OVERRIDE_LIGHTS_SIZE_IF_NECESSARY \
	const float gl_lights_size_CVAR_value = r_lights_size; \
	const float r_lights_size = ( zadmflags & ZADF_FORCE_VIDEO_DEFAULTS ) ? 1.0f : gl_lights_size_CVAR_value;

#endif // ZX_DYNLIGHT_H
