#include "templates.h"
#include "doomtype.h"
#include "doomstat.h"
#include "p_local.h"
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] linked portals
#include "actor.h"
#include "m_bbox.h"
#include "m_random.h"
#include "s_sound.h"
#include "a_sharedglobal.h"
#include "statnums.h"
#include "farchive.h"
// [BB] New #includes.
#include "network.h"
#include "sv_commands.h"
#include "features/net-session/netrole.h"	// [MGOOOOOO] zx::net::IsServer

#include <math.h>
#include <cstring>   // [Doruk-Aksoy] memset

static FCRandom pr_quake ("Quake");	// [Doruk-Aksoy] uzdoom@3ea5be1ea7: a client stream

IMPLEMENT_POINTY_CLASS (DEarthquake)
 DECLARE_POINTER (m_Spot)
END_POINTERS

//==========================================================================
//
// DEarthquake :: DEarthquake private constructor
//
//==========================================================================

DEarthquake::DEarthquake()
: DThinker(STAT_EARTHQUAKE)
{
}

//==========================================================================
//
// DEarthquake :: DEarthquake public constructor
//
//==========================================================================

// [Doruk-Aksoy] uzdoom@62afe5f0a9's fields, the maths in features/quake.
DEarthquake::DEarthquake (AActor *center, double intensityX, double intensityY, double intensityZ, int duration,
						  double damrad, double tremrad, FSoundID quakesound, int flags,
						  double waveSpeedX, double waveSpeedY, double waveSpeedZ, double falloff, int highpoint,
						  double rollIntensity, double rollWave, double damageMultiplier, double thrustMultiplier, int damage)
						  : DThinker(STAT_EARTHQUAKE)
{
	m_QuakeSFX = quakesound;
	m_Spot = center;
	m_DamageRadius = damrad;
	m_TremorRadius = tremrad;
	m_Intensity[0] = intensityX;
	m_Intensity[1] = intensityY;
	m_Intensity[2] = intensityZ;
	m_CountdownStart = duration;
	m_Countdown = duration;
	m_Flags = flags;
	m_WaveSpeed[0] = waveSpeedX;
	m_WaveSpeed[1] = waveSpeedY;
	m_WaveSpeed[2] = waveSpeedZ;
	m_Falloff = falloff;
	m_Highpoint = highpoint;
	m_MiniCount = highpoint;
	m_RollIntensity = rollIntensity;
	m_RollWave = rollWave;
	m_DamageMultiplier = damageMultiplier;
	m_ThrustMultiplier = thrustMultiplier;
	m_Damage = damage;

	// [BC] If we're the server, tell clients to do the earthquake.
	// [Doruk-Aksoy] Everything a client's view needs goes, the wave speeds, falloff, high point and roll included; the damage stays on the server.
	if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( center ))
		SERVERCOMMANDS_Earthquake( center, Wire( ), quakesound );
}

zx::quake::Clock DEarthquake::Clock() const
{
	zx::quake::Clock c = { m_Countdown, m_CountdownStart, m_Highpoint, m_MiniCount, m_Flags };
	return c;
}

zx::quake::QuakeWire DEarthquake::Wire() const
{
	zx::quake::QuakeWire w;
	for (int k = 0; k < 3; k++)
	{
		w.intensity[k] = zx::quake::ComputeWireIntensity(m_Intensity[k]);
		w.waveSpeed[k] = (float)m_WaveSpeed[k];
	}
	w.duration = m_CountdownStart;
	w.tremorRadius = (float)m_TremorRadius;
	w.flags = m_Flags;
	w.falloff = (float)m_Falloff;
	w.highpoint = m_Highpoint;
	w.rollIntensity = (float)m_RollIntensity;
	w.rollWave = (float)m_RollWave;
	return w;
}

//==========================================================================
//
// DEarthquake :: Serialize
//
//==========================================================================

void DEarthquake::Serialize (FArchive &arc)
{
	Super::Serialize (arc);
	if (SaveVersion >= 4547)
	{
		arc << m_Spot << m_Countdown << m_CountdownStart << m_TremorRadius << m_DamageRadius << m_QuakeSFX << m_Flags
			<< m_Intensity[0] << m_Intensity[1] << m_Intensity[2] << m_WaveSpeed[0] << m_WaveSpeed[1] << m_WaveSpeed[2]
			<< m_Falloff << m_Highpoint << m_MiniCount << m_RollIntensity << m_RollWave << m_DamageMultiplier << m_ThrustMultiplier << m_Damage;
		return;
	}
	// [Doruk-Aksoy] An older save's fixed-point fields, whole intensities before 4521, and A_Quake's defaults for what it did not have.
	fixed_t intensity[3], tremor, damage;
	float wave[3] = { 0, 0, 0 };
	arc << m_Spot << intensity[0] << m_Countdown << tremor << damage << m_QuakeSFX;
	if (SaveVersion < 4519)
	{
		intensity[1] = intensity[0];
		intensity[2] = 0;
		m_Flags = 0;
	}
	else
	{
		arc << intensity[1] << intensity[2] << m_Flags;
	}
	if (SaveVersion < 4520)
		m_CountdownStart = 0;
	else
		arc << m_CountdownStart;
	if (SaveVersion >= 4521)
		arc << wave[0] << wave[1] << wave[2];
	for (int k = 0; k < 3; k++)
	{
		m_Intensity[k] = (SaveVersion < 4521) ? (double)intensity[k].Raw() : FIXED2DBL(intensity[k]);
		m_WaveSpeed[k] = wave[k];
	}
	m_TremorRadius = FIXED2DBL(tremor);
	m_DamageRadius = FIXED2DBL(damage);
	m_Falloff = 0;
	m_Highpoint = m_MiniCount = 0;
	m_RollIntensity = m_RollWave = 0;
	m_DamageMultiplier = 1.0;
	m_ThrustMultiplier = 0.5;
	m_Damage = 0;
}

// [Doruk-Aksoy] The map distance from a quake's centre, across the map or in three dimensions.
static double QuakeDistance(const AActor *spot, const AActor *victim, bool threeD)
{
	const fixedvec3 d = spot->Vec3To(victim);
	const double dx = FIXED2DBL(d.x), dy = FIXED2DBL(d.y);
	const double dz = threeD ? FIXED2DBL(d.z) : 0.0;
	return sqrt(dx * dx + dy * dy + dz * dz);
}

//==========================================================================
//
// DEarthquake :: Tick
//
// Deals damage to any actors near the earthquake and makes sure it's
// making noise.
//
//==========================================================================

void DEarthquake::Tick ()
{
	if (m_Spot == NULL)
	{
		Destroy ();
		return;
	}

	// [MGOOOOOO] Each client's own quake rumbles and stops with it, so a server's makes no sound for the snapshot netcode to send as well.
	if (!zx::net::IsServer() && !S_IsActorPlayingSomething (m_Spot, CHAN_BODY, m_QuakeSFX))
	{
		S_Sound (m_Spot, CHAN_BODY | CHAN_LOOP, m_QuakeSFX, 1, ATTN_NORM);
	}
	if (m_DamageRadius > 0)
	{
		const bool falloff = (m_Flags & QF_DAMAGEFALLOFF) != 0;
		if (m_Flags & QF_AFFECTACTORS)
		{
			// [Doruk-Aksoy] Gathered before any is hit, since a death can unlink others; one destroyed meanwhile reads NULL.
			TArray<TObjPtr<AActor> > victims;
			FMultiThingsIterator it(m_Spot, FLOAT2FIXED(m_DamageRadius), FLOAT2FIXED(m_DamageRadius));
			AActor *mo;
			while ((mo = it.Next()) != NULL)
			{
				if (mo != m_Spot)
					victims.Push(TObjPtr<AActor>(mo));
			}
			for (unsigned i = 0; i < victims.Size(); i++)
			{
				if (victims[i] != NULL && m_Spot != NULL)
					DoQuakeDamage(victims[i], falloff);
			}
		}
		else
		{
			for (int i = 0; i < MAXPLAYERS; i++)
			{
				if (playeringame[i] && players[i].mo != NULL && !(players[i].cheats & CF_NOCLIP))
					DoQuakeDamage(players[i].mo, falloff);
			}
		}
	}

	if (m_MiniCount > 0)
		m_MiniCount--;
	if (--m_Countdown == 0)
	{
		if (m_Spot != NULL && S_IsActorPlayingSomething(m_Spot, CHAN_BODY, m_QuakeSFX))
		{
			S_StopSound(m_Spot, CHAN_BODY);
		}
		Destroy();
	}
}

//==========================================================================
//
// DEarthquake :: DoQuakeDamage
//
// [Doruk-Aksoy] uzdoom@62afe5f0a9's: a hit now and then unless QF_SHAKEONLY, and a push of half the intensity by default. Ours shifted the
// already fixed-point intensity a further 15 bits, so a Radius_Quake with a damage radius threw players at the speed limit.
//
//==========================================================================

void DEarthquake::DoQuakeDamage(AActor *victim, bool falloff)
{
	const double dist = QuakeDistance(m_Spot, victim, false);
	const double scale = falloff ? zx::quake::ComputeFalloff(m_Falloff, dist, m_DamageRadius) : 1.0;
	if (dist >= m_DamageRadius || victim->z > victim->floorz)
		return;
	if (!(m_Flags & QF_SHAKEONLY) && pr_quake() < 50)
	{
		const int dice = (m_Damage < 1) ? pr_quake.HitDice(1) : 0;
		P_DamageMobj(victim, NULL, NULL, zx::quake::ComputeQuakeDamage(m_Damage, dice, scale, m_DamageMultiplier), NAME_Quake);
	}
	if (!(victim->flags7 & MF7_DONTTHRUST) && m_ThrustMultiplier > 0)
	{
		const angle_t an = victim->angle + ANGLE_1 * pr_quake();
		double dvx, dvy;
		zx::quake::ComputeQuakeThrust(m_Intensity[0], m_Intensity[1], (double)an * (M_PI / 2147483648.0), m_ThrustMultiplier, scale, dvx, dvy);
		victim->velx += FLOAT2FIXED(dvx);
		victim->vely += FLOAT2FIXED(dvy);
	}
}

//==========================================================================
//
// DEarthquake::StaticGetQuakes
//
// [Doruk-Aksoy] Each quake shaking the viewer with the falloff its distance gives, a QF_GROUNDONLY one only on the ground, a QF_3D one by
// its distance in three dimensions.
//
//==========================================================================

void DEarthquake::StaticGetQuakes(AActor *victim, TArray<FQuakeState> &quakes)
{
	quakes.Clear();
	if (victim->player != NULL && (victim->player->cheats & CF_NOCLIP))
	{
		return;
	}

	TThinkerIterator<DEarthquake> iterator(STAT_EARTHQUAKE);
	DEarthquake *quake;

	while ( (quake = iterator.Next()) != NULL)
	{
		if (quake->m_Spot == NULL || !zx::quake::ComputeShakesViewer(quake->m_Flags, victim->z <= victim->floorz))
			continue;
		const double dist = QuakeDistance(quake->m_Spot, victim, (quake->m_Flags & QF_3D) != 0);
		if (dist >= quake->m_TremorRadius)
			continue;
		// [Doruk-Aksoy] Zeroed whole, padding too, since features/gamecopy compares these bytewise.
		FQuakeState s;
		memset(&s, 0, sizeof(s));
		s.clock = quake->Clock();
		for (int k = 0; k < 3; k++)
		{
			s.intensity[k] = quake->m_Intensity[k];
			s.waveSpeed[k] = quake->m_WaveSpeed[k];
		}
		s.rollIntensity = quake->m_RollIntensity;
		s.rollWave = quake->m_RollWave;
		s.falloff = zx::quake::ComputeFalloff(quake->m_Falloff, dist, quake->m_TremorRadius);
		quakes.Push(s);
	}
}

int DEarthquake::StaticQuakeIntensities(const TArray<FQuakeState> &quakes, FQuakeJiggers &jiggers)
{
	return zx::quake::ComputeJiggers(quakes.Size() ? &quakes[0] : NULL, quakes.Size(), FIXED2DBL(r_TicFrac), jiggers);
}

int DEarthquake::StaticGetQuakeIntensities(AActor *victim, FQuakeJiggers &jiggers)
{
	TArray<FQuakeState> quakes;
	StaticGetQuakes(victim, quakes);
	return StaticQuakeIntensities(quakes, jiggers);
}

//==========================================================================
//
// P_StartQuake
//
//==========================================================================

bool P_StartQuakeXYZ(AActor *activator, int tid, double intensityX, double intensityY, double intensityZ, int duration,
	double damrad, double tremrad, FSoundID quakesfx, int flags,
	double waveSpeedX, double waveSpeedY, double waveSpeedZ, double falloff, int highpoint,
	double rollIntensity, double rollWave, double damageMultiplier, double thrustMultiplier, int damage)
{
	AActor *center;
	bool res = false;

	// [Doruk-Aksoy] UZDoom's 0 to 9, where ours raised a nonzero intensity to 1.
	intensityX = clamp<double>(intensityX, 0.0, 9.0);
	intensityY = clamp<double>(intensityY, 0.0, 9.0);
	intensityZ = clamp<double>(intensityZ, 0.0, 9.0);

	if (tid == 0)
	{
		if (activator != NULL)
		{
			new DEarthquake(activator, intensityX, intensityY, intensityZ, duration, damrad, tremrad,
				quakesfx, flags, waveSpeedX, waveSpeedY, waveSpeedZ, falloff, highpoint, rollIntensity, rollWave, damageMultiplier, thrustMultiplier, damage);
			return true;
		}
	}
	else
	{
		FActorIterator iterator (tid);
		while ( (center = iterator.Next ()) )
		{
			res = true;
			new DEarthquake(center, intensityX, intensityY, intensityZ, duration, damrad, tremrad,
				quakesfx, flags, waveSpeedX, waveSpeedY, waveSpeedZ, falloff, highpoint, rollIntensity, rollWave, damageMultiplier, thrustMultiplier, damage);
		}
	}

	return res;
}

bool P_StartQuake(AActor *activator, int tid, double intensity, int duration, double damrad, double tremrad, FSoundID quakesfx)
{	//Maintains original behavior by passing 0 to intensityZ, flags, and everything else after QSFX.
	return P_StartQuakeXYZ(activator, tid, intensity, intensity, 0, duration, damrad, tremrad, quakesfx, 0, 0, 0, 0, 0, 0, 0, 0, 1.0, 0.5, 0);
}
