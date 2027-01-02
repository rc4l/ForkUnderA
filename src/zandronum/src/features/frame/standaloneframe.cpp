// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/standaloneframe.h"
#include "features/frame/computation/actorcull_compute.h"
#include "features/frame/computation/cameraseen_compute.h"
#include "features/actor-layout/actorprefetch.h"   // [Doruk-Aksoy] PrefetchAhead
#include "features/frame/computation/ticstream_compute.h"
#include "features/viewsetup/spriteview.h"     // [Doruk-Aksoy] the view's actor, which the tic stream leaves out
#include "features/rendersettings/colormap.h"   // [Doruk-Aksoy] gl_fixedcolormap

#include "features/levelmesh/staticmesh.h"     // [rc4l] DynClear
#include "features/hitboxviz/hitboxviz.h"         // [rc4l] CollectBackendFrame
#include "features/levelmesh/flatmesh.h"       // [rc4l] PlayerWalkActive, ClearSprites, RecordSpriteSweep
#include "features/levelmesh/wallcache.h"      // [rc4l] InvalidateMovedSectors
#include "features/framephase/framephase.h"     // [rc4l] the walk, rebake and actor phases
#include "features/levelmesh/walldecals.h"     // [rc4l] BuildWallDecals
#include "features/horizon/horizon.h"
#include "features/visibility/viswalk.h"
#include "features/hwrender/backendonly.h"
#include "features/sprites/spritebuild.h"
#include "features/modelreach/modelreach.h"     // [Doruk-Aksoy] the wide actors and the sectors the walks reached
#include "features/gamecopy/actors.h"        // [rc4l] the actor records the sweep reads
#include "features/gamecopy/particles.h"     // [rc4l] the particles the walks reach
#include "features/gamecopy/players.h"       // [rc4l] the camera textures the copy holds
#include "features/jobs/jobs.h"                // [Doruk-Aksoy] the lanes the sweep culls on
#include "features/jobs/computation/joinparts_compute.h"   // [Doruk-Aksoy] Padded, each lane's chunk on lines of its own
#include "features/telemetry/telemetry.h"      // [Doruk-Aksoy] scene/actor_sweep

#include "actor.h"
#include "c_cvars.h"   // [Doruk-Aksoy] CVarSetGeneration
#include "dthinker.h"
#include "p_effect.h"
#include "po_man.h"
#include "r_defs.h"
#include "r_state.h"   // [rc4l] subsectors
#include "textures/textures.h"

#include <algorithm>
#include <cstdint>   // [Doruk-Aksoy] uintptr_t
#include <cstddef>
#include <vector>

// [rc4l] Standalone walks the player's view without GL for its sky surfaces, the automap and the cull, as GL's walk serves GL; about 0.04 ms on wdiex02.
CVAR(Bool, fua_vis_walk, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Bool, fua_dg_gpusprites)
EXTERN_CVAR(Bool, gl_render_things)
// [Doruk-Aksoy] The tic stream's derive run on the beside pool while the player's view is walked, rather than after every walk.
CVAR(Bool, fua_tic_overlap, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace frame {

namespace {

// [rc4l] The particles in a subsector a walk reached, queued for deriving once the walk is done.
void WalkParticles(subsector_t *sub, sector_t *sector)
{
	if (!gl_render_things) return;
	for (WORD i = zx::gamecopy::FirstParticleIn(int(sub - subsectors)); i != NO_PARTICLE; i = zx::gamecopy::CopiedParticle(i)->snext)
		zx::sprites::QueueParticle(zx::gamecopy::CopiedParticle(i), sector);
}

// [rc4l] An actor a stacked view's or mirror's walk reached, its sprite or model derived inside that view.
void PortalActor(const zx::gamecopy::ActorRecord &thing)
{
	zx::sprites::BuildSprite(thing);
}

// [rc4l] The actors the sweep keeps, reused frame to frame.
std::vector<const zx::gamecopy::ActorRecord *> g_swept;

// [Doruk-Aksoy] What the sweep makes of an actor: kept, or why it is left out.
enum SweepVerdict { kSweepKept, kSweepNoSector, kSweepBehind, kSweepOffScreen, kSweepVerdicts };

// [Doruk-Aksoy] Read from the record's packed point (ComputeActorCullPoint), which holds the record's size and place as the test wants them.
SweepVerdict VerdictOf(const zx::gamecopy::ActorCullPoint &point, const float *mvp)
{
	if (point.pad < 0.f) return kSweepNoSector;
	if (mvp == NULL) return kSweepKept;
	const int cull = ComputeActorCull(mvp, point.x, point.up, point.y, point.pad);
	return cull == kActorBehind ? kSweepBehind : cull == kActorOffScreen ? kSweepOffScreen : kSweepKept;
}

// [Doruk-Aksoy] One lane's run of the actors: those it kept, in record order, and how many got each verdict.
struct SweepChunk
{
	std::vector<const zx::gamecopy::ActorRecord *> kept;
	int verdicts[kSweepVerdicts];
};
// [Doruk-Aksoy] Padded, since lanes cull neighbouring chunks at once and every actor's verdict wrote a line both chunks were in.
std::vector<zx::jobs::Padded<SweepChunk>> g_sweepChunks;
// [Doruk-Aksoy] Actors a lane culls at a time.
const int kSweepChunk = 512;

int g_verdicts[kSweepVerdicts];   // [Doruk-Aksoy] the last sweep's count of each verdict, of g_sweepCount actors
int g_sweepCount = 0;

// [Doruk-Aksoy] The actors the frustum may hold, culled into g_swept, which reads only the copy and the view and so may come before the walks.
void SweepView()
{
	int *const verdicts = g_verdicts;
	for (int v = 0; v < kSweepVerdicts; v++) verdicts[v] = 0;
	g_swept.clear();
	// [Doruk-Aksoy] This view's own matrix, since SceneMVP is the backend's last frame's, or a camera texture's, until this frame records.
	float viewMvp[16];
	const float *mvp = zx::hwrender::ViewMVPNow(viewMvp) ? viewMvp : NULL;
	int count;
	const zx::gamecopy::ActorRecord *records = zx::gamecopy::Actors(count);
	int pointCount = 0;
	const zx::gamecopy::ActorCullPoint *points = zx::gamecopy::ActorCullPoints(pointCount);
	// [Doruk-Aksoy] The points are taken with the records, one each, so a fill always holds as many of both.
	if (points == NULL || pointCount != count) count = 0;
	g_sweepCount = count;
	{
		ZX_ZONE("scene/actor_sweep");   // [Doruk-Aksoy] the actors culled against the view, before any is derived
		if (count > 0)
		{
			// [Doruk-Aksoy] Chunks of the records culled on the lanes, their kept lists joined in chunk order so the batch is in record order as one pass made it.
			const int chunks = zx::jobs::ComputeChunkCount(count, kSweepChunk);
			if ((int)g_sweepChunks.size() < chunks) g_sweepChunks.resize(chunks);
			auto sweep = [&](int lo, int hi, int)
			{
				SweepChunk &sc = g_sweepChunks[lo / kSweepChunk].value;
				sc.kept.clear();
				for (int &v : sc.verdicts) v = 0;
				for (int i = lo; i < hi; i++)
				{
					const SweepVerdict v = VerdictOf(points[i], mvp);
					sc.verdicts[v]++;
					if (v == kSweepKept) sc.kept.push_back(&records[i]);
				}
			};
			zx::jobs::Pool().ParallelChunks(count, kSweepChunk, sweep);
			for (int c = 0; c < chunks; c++)
			{
				const SweepChunk &sc = g_sweepChunks[c].value;
				g_swept.insert(g_swept.end(), sc.kept.begin(), sc.kept.end());
				for (int v = 0; v < kSweepVerdicts; v++) verdicts[v] += sc.verdicts[v];
			}
		}
	}
}

// [Doruk-Aksoy] The kept actors a camera texture's walk reached, as a mirror's view takes them, since one behind the walls the camera faces costs a sprite a frame and shows nothing.
void KeepReached()
{
	static std::vector<unsigned char> reached;
	reached.resize(g_swept.size());
	const auto ask = [](int lo, int hi, int) { for (int i = lo; i < hi; i++) reached[i] = zx::modelreach::ActorReached(*g_swept[i]); };
	zx::jobs::Pool().ParallelChunks((int)g_swept.size(), kSweepChunk, ask);
	size_t kept = 0;
	for (size_t i = 0; i < g_swept.size(); i++) if (reached[i]) g_swept[kept++] = g_swept[i];
	g_swept.resize(kept);
}

// [rc4l] The actors the frustum may hold, derived; taken from the thinker list, which is where they live, rather than found by a walk.
// [Doruk-Aksoy] `swept` when SweepView ran before the walks, and `ticBuilt` when the tic stream was made beside them.
void SweepActors(bool ticStream, bool newTic, bool swept, bool ticBuilt)
{
	if (!swept) SweepView();
	if (fua_vis_walk && !zx::levelmesh::PlayerWalkActive()) KeepReached();
	const int *const verdicts = g_verdicts;
	const int count = g_sweepCount;
	// [Doruk-Aksoy] The tic stream made when it is stale, and every frame shared out between it and the frame's.
	if (ticStream)
	{
		const zx::gamecopy::ActorRecord *const *kept = g_swept.empty() ? NULL : &g_swept[0];
		if (newTic && !ticBuilt)
		{
			zx::levelmesh::DynClearTic();
			zx::sprites::BuildTicSprites(kept, (int)g_swept.size());
		}
		zx::sprites::SplitFrameSprites(kept, (int)g_swept.size());
	}
	else if (!g_swept.empty()) zx::sprites::BuildSprites(&g_swept[0], (int)g_swept.size());
	if (!zx::levelmesh::PlayerWalkActive())
	{
		zx::levelmesh::RecordCameraSweep(verdicts[kSweepKept], (int)g_swept.size());
		return;
	}
	zx::levelmesh::RecordSpriteSweep(count, verdicts[kSweepNoSector], verdicts[kSweepBehind], verdicts[kSweepOffScreen], verdicts[kSweepKept]);
}

// [Doruk-Aksoy] Walked sides or sectors a lane reads for camera textures at a time.
const int kCameraChunk = 512;
void MeetCamera(const CamerasSeen &seen, FTextureID texture, std::vector<int> &into)
{
	if (seen.Asks(texture.GetIndex())) into.push_back(texture.GetIndex());
}

// [rc4l] The camera textures on what the player's walk saw, drawn again next frame, as GL's binding one marks it; the rest keep their last picture, as GL's do.
void MarkSeenCameraTextures(const zx::levelmesh::WalkedThisFrame &walked)
{
	static std::vector<FCanvasTexture *> canvases;
	static std::vector<int> cameras;
	static CamerasSeen seen;
	canvases.clear();
	cameras.clear();
	// [rc4l] features/gamecopy: the cameras and the map's textures as the copy holds them, since ACS SetCameraToTexture and a switch change the live ones from a tic beside this frame.
	for (const zx::gamecopy::CameraTexture &c : zx::gamecopy::CameraTextures())
		if (c.texture != NULL) { canvases.push_back(c.texture); cameras.push_back(c.picnum.GetIndex()); }
	if (cameras.empty()) return;
	seen.Begin(cameras);
	// [Doruk-Aksoy] Across the lanes, each chunk listing the cameras it met, since reading every walked surface took 0.2 ms of each Ar Luminae frame.
	static std::vector<zx::jobs::Part<int>> met;
	zx::jobs::ComputeEmptyParts(met, zx::jobs::ComputeChunkCount(walked.sideCount, kCameraChunk) + zx::jobs::ComputeChunkCount(walked.sectorCount, kCameraChunk));
	auto readSides = [&walked](int lo, int hi, int)
	{
		std::vector<int> &into = met[lo / kCameraChunk].items;
		for (int i = lo; i < hi; i++)
		{
			zx::actorlayout::PrefetchAhead(i, hi, sizeof(sides[0].rc.textures), [&walked](int k) { return &sides[walked.sides[k]].rc.textures; });
			for (int part = side_t::top; part <= side_t::bottom; part++) MeetCamera(seen, sides[walked.sides[i]].rc.GetTexture(part), into);
		}
	};
	const int sectorParts = zx::jobs::ComputeChunkCount(walked.sideCount, kCameraChunk);
	auto readSectors = [&walked, sectorParts](int lo, int hi, int)
	{
		std::vector<int> &into = met[sectorParts + lo / kCameraChunk].items;
		for (int i = lo; i < hi; i++)
		{
			zx::actorlayout::PrefetchAhead(i, hi, sizeof(sectors[0].rc.planes), [&walked](int k) { return &sectors[walked.sectors[k]].rc.planes; });
			const sector_t &s = sectors[walked.sectors[i]];
			MeetCamera(seen, s.rc.GetTexture(sector_t::floor), into);
			MeetCamera(seen, s.rc.GetTexture(sector_t::ceiling), into);
			// [MGOOOOOO] And the control lines' sides its 3D floors show, which no walk reaches.
			if (s.e == NULL) continue;
			for (unsigned k = 0; k < s.e->rcXFloor.ffloors.Size(); k++)
				if (const side_t *side = zx::levelmesh::FFControlSide(s.e->rcXFloor.ffloors[k])) MeetCamera(seen, side->rc.GetTexture(side_t::mid), into);
		}
	};
	zx::jobs::Pool().ParallelChunks(walked.sideCount, kCameraChunk, readSides);
	zx::jobs::Pool().ParallelChunks(walked.sectorCount, kCameraChunk, readSectors);
	for (const zx::jobs::Part<int> &part : met) for (int t : part.items) seen.Note(t);
	for (size_t i = 0; i < canvases.size(); i++)
		if (seen.Seen(cameras[i])) canvases[i]->NeedUpdate();
}

} // namespace

void StandaloneScene()
{
	if (!zx::hwrender::StandaloneActive()) return;
	// [Doruk-Aksoy] The pool's workers sleep between frames, so they are woken here to spin into the walk's clip, the frame's first job, instead of waking ~13 us into it.
	zx::jobs::Pool().Wake();
	const zx::levelmesh::SceneScope scene;
	// [Doruk-Aksoy] The tic stream (features/sprites), on the bindless path only; a camera texture's view keeps it, since its pass leaves it out, so only switching the path off drops it.
	const bool ticEnabled = fua_dg_gpusprites && zx::hwrender::TicSpritesSupported();
	const bool ticStream = ticEnabled && zx::levelmesh::PlayerWalkActive();
	static TicStreamStamp ticBuilt;
	static bool ticLive = false;
	const TicStreamStamp ticNow = { zx::gamecopy::FillCount(), CVarSetGeneration(), (uintptr_t)zx::viewsetup::SpriteView().ViewActor(), (unsigned)gl_fixedcolormap };
	const bool newTic = ticStream && ComputeTicStreamStale(ticLive, ticBuilt, ticNow);
	if (!ticEnabled && ticLive) { zx::levelmesh::DynClearTic(); ticLive = false; }
	if (newTic) { ticBuilt = ticNow; ticLive = true; }
	// [rc4l] Last frame's sprites are dead the moment the camera moves, marks age on the frame clock, and a sector that moved has invalidated its cached geometry.
	// [Doruk-Aksoy] A camera texture's view, which its pass draws at once, holds the stream alone: its own walk's particles and decals and its own sweep's actors, not the player's last frame.
	const bool cameraView = !zx::levelmesh::PlayerWalkActive();
	const zx::levelmesh::CameraCapture capture(cameraView);
	zx::levelmesh::DynClear();
	if (!cameraView) zx::levelmesh::ClearSprites();
	// [Doruk-Aksoy] A new tic's stream derived on the beside pool's lanes while the wide actors are found and the player's own view is walked, which leaves the pool's lanes two-thirds idle; joined before the portal walks, which move the view it reads.
	const bool overlap = fua_tic_overlap && fua_vis_walk && zx::levelmesh::PlayerWalkActive() && newTic && !cameraView;
	if (overlap)
	{
		SweepView();
		zx::levelmesh::DynClearTic();
		zx::sprites::BeginTicSprites(g_swept.empty() ? NULL : &g_swept[0], (int)g_swept.size(), zx::jobs::BesidePool());
	}
	zx::horizon::UpdateHorizons();
	// [Doruk-Aksoy] The actors wider than their radius, before a stacked view's or mirror's walk hands its actors over.
	zx::modelreach::PrepareWide();
	// [rc4l] The walks first, so a sector or side that moved or relit is re-baked only once one of them reaches it.
	const bool walked = fua_vis_walk && zx::levelmesh::PlayerWalkActive();
	const zx::visibility::WalkHooks hooks = { WalkParticles, PortalActor, zx::levelmesh::BuildWallDecals, zx::sprites::BuildQueuedParticles };
	if (walked)
	{
		const zx::framephase::Scope walkPhase(zx::framephase::kPhaseWalk);
		zx::visibility::WalkView(true, true, &hooks);
		if (overlap) zx::sprites::FinishTicSprites();
		zx::visibility::WalkPortalViews(&hooks);
	}
	// [rc4l] A camera texture's view walks for its own sky surfaces, so another sky than the level's shows on its screen.
	else if (fua_vis_walk) zx::visibility::WalkCameraView(&hooks);
	zx::levelmesh::WalkedThisFrame walkedSet;
	walkedSet.sectors = zx::visibility::SectorsWalkedThisFrame(walkedSet.sectorCount);
	walkedSet.sides = zx::visibility::SidesWalkedThisFrame(walkedSet.sideCount);
	{
		const zx::framephase::Scope rebakePhase(zx::framephase::kPhaseRebake);
		// [Doruk-Aksoy] A camera's walk lists what it reached too, so its pass no longer rebakes every moved sector of the level each frame.
		zx::levelmesh::InvalidateMovedSectors(fua_vis_walk ? &walkedSet : NULL);
	}
	if (walked) MarkSeenCameraTextures(walkedSet);
	// [rc4l] The hitbox view's boxes for the player's view, from the sectors its walk reached as GL's RenderThings takes them, or every sector with xray.
	if (zx::levelmesh::PlayerWalkActive()) zx::hitboxviz::CollectBackendFrame(camera, walkedSet.sectors, walkedSet.sectorCount);
	const zx::framephase::Scope actorsPhase(zx::framephase::kPhaseActors);
	// [Doruk-Aksoy] What the walks reached, so a wide actor whose centre is in a map section out of view is still drawn from a sector under it; a camera's walk marked its own.
	if (!cameraView) zx::modelreach::MarkReached(walkedSet.sectors, walkedSet.sectorCount);
	SweepActors(ticStream, newTic, overlap, overlap);
}

}} // namespace zx::frame
