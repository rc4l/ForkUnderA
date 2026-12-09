// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/attach-light/attachlight.h"
#include "features/attach-light/computation/attachlight_compute.h"
#include "features/gldefs/gldefs.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/ghostactor.h"
#include "features/postprocess/postprocess.h"

#include "actor.h"
#include "farchive.h"
#include "info.h"
#include "network.h"

#include <unordered_set>

namespace zx { namespace attachlight {

namespace {

// [Doruk-Aksoy] The light names a dedicated server read from GLDEFS, by name index.
std::unordered_set<int> g_serverNames;

// [Doruk-Aksoy] Whether GLDEFS defines `def`: a client's parsed definitions, a dedicated server's names.
bool LightDefined(FName def)
{
	if (zx::net::IsServer()) return g_serverNames.count(def.GetIndex()) != 0;
	return gl_HasLightDefaults(def.GetIndex());
}

// [Doruk-Aksoy] Whether this machine changes the actor's lights itself: offline, the server, or a client for an actor of its own.
bool ChangesHere(const AActor *actor)
{
	return !NETWORK_InClientModeAndActorNotClientHandled(actor);
}

// [Doruk-Aksoy] The class holds lights from now on, so its actors' state changes are no longer skipped as unlit.
void MarkClassLit(const AActor *actor)
{
	actor->GetClass()->ActorInfo->FuaLightsAttached = true;
}

// [Doruk-Aksoy] Attaches the actor's lights again at once, and on a snapshot client its mirror's, which reads them from it.
void Relight(AActor *actor)
{
	MarkClassLit(actor);
	gl_SetActorLights(actor);
	if (zx::net::InClientMode() && actor->NetID != 0)
	{
		AActor *mirror = zx::netsnapshot::MirrorForNetID(actor->NetID, false);
		if (mirror != NULL && mirror != actor) gl_SetActorLights(mirror);
	}
}

int Find(const AActor *actor, FName id)
{
	const TArray<UserLight> &lights = actor->Ext().UserLights;
	return ComputeFindUserLight(lights.Size() ? &lights[0] : nullptr, lights.Size(), id.GetIndex());
}

// [Doruk-Aksoy] Puts `light` in its id's place, or after the rest for a new id, as UZDoom's FindUserLight does, then sends it.
void Set(AActor *actor, const UserLight &light)
{
	const int at = Find(actor, ENamedName(light.id));
	TArray<UserLight> &lights = actor->ExtW().UserLights;
	if (at >= 0) lights[at] = light;
	else lights.Push(light);
	Relight(actor);
	zx::netreplication::SendUserLight(actor, light, -1);
}

void Drop(AActor *actor, int at)
{
	const FName id = ENamedName(actor->Ext().UserLights[at].id);
	actor->ExtW().UserLights.Delete(at);
	Relight(actor);
	zx::netreplication::SendUserLightRemoved(actor, id.GetChars());
}

void ReadLightNamePart(int, const zx::postprocess::DeclarationPart &part)
{
	if (part.clearLights) g_serverNames.clear();
	else if (!part.light.empty()) g_serverNames.insert(FName(part.light.c_str()).GetIndex());
}

// [Kaori-Chani] A light as a snapshot mirror's props carry it, by name, as #630's command sends it.
UserLight LightOfProps(const SnapPropsLight &told)
{
	UserLight light;
	light.id = FName(told.id, told.idLen, false).GetIndex();
	if (told.defLen != 0)
	{
		light.def = FName(told.def, told.defLen, false).GetIndex();
		return light;
	}
	light.type = told.type;
	light.color = told.color;
	light.radius1 = told.radius1;
	light.radius2 = told.radius2;
	light.flags = told.flags;
	return light;
}

// [Kaori-Chani] Sets a mirror's lights to those its props carry, attaching them again only where
// the list moved, since a change to any other field brings the props again.
void MirrorLights(AActor *mirror, const SnapProps &props)
{
	TArray<UserLight> told;
	if (props.flags3 & SNAP_PROPS3_LIGHTS)
		for (unsigned i = 0; i < props.lightCount && i < SNAP_PROPS_LIGHTS_MAX; i++)
			told.Push(LightOfProps(props.lights[i]));
	const TArray<UserLight> &held = mirror->Ext().UserLights;
	if (ComputeSameUserLights(told.Size() ? &told[0] : nullptr, told.Size(),
		held.Size() ? &held[0] : nullptr, held.Size()))
		return;
	mirror->ExtW().UserLights = told;
	Relight(mirror);
}

// [Kaori-Chani] Installed at start-up, since net-snapshot can't include this feature.
static const bool s_mirrorLights = (zx::netsnapshot::SetMirrorLights(&MirrorLights), true);

} // namespace

bool AttachDef(AActor *self, FName id, FName def)
{
	// [Doruk-Aksoy] uzdoom@e24c9c28ea: never on an actor being destroyed.
	if (self == NULL || (self->ObjectFlags & OF_EuthanizeMe) || !LightDefined(def)) return false;
	if (!ChangesHere(self)) return true;
	UserLight light;
	light.id = id.GetIndex();
	light.def = def.GetIndex();
	Set(self, light);
	return true;
}

bool AttachDirect(AActor *self, FName id, int type, int color, int radius1, int radius2, int flags)
{
	if (self == NULL || (self->ObjectFlags & OF_EuthanizeMe)) return false;
	if (!ChangesHere(self)) return true;
	UserLight light;
	light.id = id.GetIndex();
	light.type = type;
	light.color = unsigned(color);
	light.radius1 = radius1;
	light.radius2 = radius2;
	light.flags = flags;
	Set(self, light);
	return true;
}

bool Remove(AActor *self, FName id)
{
	if (self == NULL) return false;
	const int at = Find(self, id);
	if (at < 0) return false;
	if (ChangesHere(self)) Drop(self, at);
	return true;
}

void TakeFromServer(AActor *actor, const UserLight &light)
{
	if (actor != NULL) Set(actor, light);
}

void RemoveFromServer(AActor *actor, FName id)
{
	const int at = actor != NULL ? Find(actor, id) : -1;
	if (at >= 0) Drop(actor, at);
}

void SendTo(AActor *actor, unsigned client)
{
	const TArray<UserLight> &lights = actor->Ext().UserLights;
	for (unsigned i = 0; i < lights.Size(); i++)
		zx::netreplication::SendUserLight(actor, lights[i], int(client));
}

void Serialize(FArchive &arc, AActor *actor)
{
	DWORD count = actor->Ext().UserLights.Size();
	arc << count;
	if (count == 0)
		return;
	TArray<UserLight> &lights = actor->ExtW().UserLights;
	lights.Resize(count);
	for (DWORD i = 0; i < count; ++i)
	{
		UserLight &l = lights[i];
		FName id = ENamedName(l.id), def = ENamedName(l.def);
		DWORD color = l.color;
		arc << id << def << l.type << color << l.radius1 << l.radius2 << l.flags;
		l.id = id.GetIndex();
		l.def = def.GetIndex();
		l.color = color;
	}
	if (arc.IsLoading()) MarkClassLit(actor);
}

void ReadLightNames(const char *gameDefsLump)
{
	g_serverNames.clear();
	zx::postprocess::ForEachDefsPart(gameDefsLump, &ReadLightNamePart);
}

} }
