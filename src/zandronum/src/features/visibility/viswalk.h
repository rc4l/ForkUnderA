// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The player's visible set without GL: GL's BSP walk and clipper, marking what can be seen and building nothing.

#ifndef ZX_VISWALK_H
#define ZX_VISWALK_H

#include "features/portals/computation/portaleye_compute.h"

struct subsector_t;
struct sector_t;
struct line_t;
namespace zx { namespace gamecopy { struct ActorRecord; } }

namespace zx { namespace leveledit { struct LevelPatch; } }

namespace zx { namespace visibility {

// [rc4l] What the walks hand their caller as they go, each NULL when unwanted: a subsector's particles with its sector as GL's walk sees it, a stacked view's or mirror's actors from inside that view, and the sidedefs carrying decals that a view saw, from inside it, ordered by index.
struct WalkHooks
{
	void (*particles)(subsector_t *sub, sector_t *sector);   // [Doruk-Aksoy] `sector` may be a fake flat that lives only for the call: copy from it, never keep it
	void (*sprite)(const zx::gamecopy::ActorRecord &thing);
	void (*decals)(const int *sides, int count);
	void (*walked)();   // [Doruk-Aksoy] the view's walk done and its decals not yet handed, while the view it walked from still stands
};

// [rc4l] Walk the BSP from the current view as GL's walk does; `publish` hands what it reaches to the player's walk bits, `derive` makes the player's sky surfaces and collects the stacked views, skyboxes and mirrors it looks into, and `hooks` takes its particles and decals.
void WalkView(bool publish = false, bool derive = false, const WalkHooks *hooks = 0);

// [rc4l] Walk each stacked view, skybox and line mirror the last derived WalkView looked into, from its own eye, as GL's portals walk them: their walk bits and sky surfaces, and each stacked view's and mirror's actors and decals to `hooks` from inside that view.
void WalkPortalViews(const WalkHooks *hooks);

// [rc4l] A camera texture's walk from the view BeginViewpoint set up, for the sky surfaces GL's walk of RenderViewpoint captures into the camera's list, and nothing else of the frame's.
// [Doruk-Aksoy] Its particles and decals go to `hooks`, and the sectors it reached are marked for the wide actors, as the player's walk's are.
void WalkCameraView(const WalkHooks *hooks);


// [rc4l] What every walk since the player's last derived WalkView reached (the player's view, a stacked view, a skybox, a mirror), each once: the sectors whose change re-bakes something reached (a subsector's own and render sector, a seg's two sectors, the control sectors of their 3D floors, a fill's model), and the sidedefs.
const int *SectorsWalkedThisFrame(int &count);
const int *SidesWalkedThisFrame(int &count);

// [Doruk-Aksoy] What visual line portal `origin` does to an eye now, from the render copy's vertices and planes, as P_LinePortalMove reads the game's; its rc.portaldest must name a line.
zx::portaltable::PortalMove LinePortalMove(const line_t *origin);

// [rc4l] Forget the level's walk, at level unload.
void ForgetWalk();
// [Doruk-Aksoy] features/level-edit: what the walks keep of the BSP and the map, for only what a change touched.
void PatchWalk(const leveledit::LevelPatch &patch);

}} // namespace zx::visibility

#endif // ZX_VISWALK_H
