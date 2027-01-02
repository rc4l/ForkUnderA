// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/own-eye/owneye.h"

#include "features/dev-mode/devmode.h"
#include "features/gamecopy/actors.h"
#include "features/gamecopy/gamecopy.h"
#include "features/gamecopy/lights.h"
#include "features/gamecopy/players.h"
#include "features/handoff/effects.h"
#include "features/handoff/gamethread.h"
#include "features/telemetry/telemetry.h"

#include "actor.h"
#include "c_cvars.h"
#include "cl_demo.h"
#include "cl_main.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "r_utility.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>

// [Doruk-Aksoy] Off, the view waits for the whole tic as everything else does, for a test to hold the early one to.
CVAR(Bool, fua_own_eye_early, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace owneye {

namespace {

// [Doruk-Aksoy] What the tic in flight gives: the handoff's while idle, the game thread's while armed, the main thread's once ready.
enum SlotState { kIdle, kArmed, kReady };
struct Slot
{
	Place at;
	unsigned int viewer = 0;
	bool jumped = false;
	std::vector<zx::portaltable::PortalViewCrossing> crossings;
	int64_t armedNs = 0;
};
Slot g_slot;
std::atomic<int> g_state(kIdle);
Placements g_placed;       // [Doruk-Aksoy] the running tic's, read by the handoff
int g_movedTic = -1;       // [Doruk-Aksoy] the map tic the local player last moved in, early eye or not
bool g_came = false;       // [Doruk-Aksoy] whether the last armed tic gave its eye

// [Doruk-Aksoy] The main thread's: what the frames show.
View g_view;
bool g_known = false;      // [Doruk-Aksoy] whether g_view's end was the one last shown
bool g_latched = false;    // [Doruk-Aksoy] whether the armed tic's eye is in g_view
bool g_use = false;        // [Doruk-Aksoy] whether this frame's view from the player's eyes takes g_view
bool g_jumpNext = false;
int g_shownTic = -1;       // [Doruk-Aksoy] the tics done as of g_view's end
int g_crossedTic = -1;     // [Doruk-Aksoy] the tics done as of the last that took the player through a portal
int g_copyShownTic = -1;   // [Doruk-Aksoy] the tics done in the copy the last frame showed on its own
int g_body = -1;           // [Doruk-Aksoy] the player's record in the last fill
unsigned int g_bodyId = 0;
int g_level = -1;
unsigned g_applied = 0;    // [Doruk-Aksoy] the g_view serial and fill the records were last moved for
unsigned g_appliedFill = 0;
bool g_appliedStill = false;

// [Doruk-Aksoy] A record that goes with the player, its ends as the fill took them.
struct Rider
{
	int index;
	unsigned int id;
	Place from, to;
	Carried kind;
	int released;          // [Doruk-Aksoy] tics since it was let go, 0 for one still carried
	Place shift;           // [Doruk-Aksoy] how far its end was last moved
	uint32_t startFacing;  // [Doruk-Aksoy] the body's facing its start was put by
};
std::vector<Rider> g_riders, g_lastRiders;
struct RiderLight { int index; fixed_t x, y, z; int rider; };
std::vector<RiderLight> g_lights;
Place g_bodyFrom, g_bodyTo;
uint32_t g_lastFacing = 0;   // [Doruk-Aksoy] the body's facing a tic before the copy's, since a player's PrevAngle is already the new one
int g_bodyTic = -1;
bool g_anyTurning = false;
uint32_t g_turnedTo = 0;

Place FromOf(const zx::gamecopy::ActorRecord &r)
{
	Place p;
	p.x = r.PrevX.Raw(); p.y = r.PrevY.Raw(); p.z = r.PrevZ.Raw(); p.angle = r.PrevAngle;
	return p;
}

Place ToOf(const zx::gamecopy::ActorRecord &r)
{
	Place p;
	p.x = r.x.Raw(); p.y = r.y.Raw(); p.z = r.z.Raw(); p.angle = r.angle;
	return p;
}

Place Between(const Place &a, const Place &b)
{
	Place p;
	p.x = b.x - a.x; p.y = b.y - a.y; p.z = b.z - a.z;
	return p;
}

Place Shifted(const Place &p, const Place &by, double share)
{
	Place out = p;
	out.x += int64_t(double(by.x) * share);
	out.y += int64_t(double(by.y) * share);
	out.z += int64_t(double(by.z) * share);
	return out;
}

// [Doruk-Aksoy] Whether the copy's own tic took the player through a portal, so a carried record's two ends may lie on two sides of it.
bool CopyCrossed() { return g_crossedTic == zx::gamecopy::CopyTic(); }

// [Doruk-Aksoy] The records of this fill that go with the player, and those let go in the last few tics.
void ListRiders()
{
	g_lastRiders.swap(g_riders);
	g_riders.clear();
	g_anyTurning = false;
	int count;
	const int *const carried = zx::gamecopy::CarriedActors(count);
	for (int i = 0; i < count; i++)
	{
		const zx::gamecopy::ActorRecord &r = *zx::gamecopy::Record(carried[i]);
		if (carried[i] == g_body) continue;
		const Place from = FromOf(r), to = ToOf(r);
		g_riders.push_back({ carried[i], r.id, from, to, Carried(r.carried), 0, Place(), ComputeStartFacing(from, to, g_bodyFrom, g_bodyTo, g_lastFacing, g_bodyTo.angle) });
		g_anyTurning |= r.carried == kCarriedTurning;
	}
	const size_t held = g_riders.size();
	for (const Rider &was : g_lastRiders)
	{
		if (was.released + 1 >= kReleaseTics) continue;
		bool still = false;
		for (size_t i = 0; i < held && !still; i++) still = g_riders[i].id == was.id;
		if (still) continue;
		// [Doruk-Aksoy] Records keep near their place from fill to fill, so one that did not is let go at once rather than looked for.
		for (int at = was.index; at >= 0 && at > was.index - 64; at--)
		{
			const zx::gamecopy::ActorRecord *const r = zx::gamecopy::Record(at);
			if (r == NULL || r->id != was.id) continue;
			g_riders.push_back({ at, r->id, FromOf(*r), ToOf(*r), kNotCarried, was.released + 1, CopyCrossed() ? Place() : was.shift, 0u });
			break;
		}
	}
	g_lights.clear();
	int lights;
	const zx::gamecopy::LightRecord *const list = zx::gamecopy::Lights(lights);
	for (int i = 0; i < lights; i++)
	{
		if (list[i].targetRecord < 0) continue;
		if (list[i].targetRecord == g_body) { g_lights.push_back({ i, list[i].x, list[i].y, list[i].z, -1 }); continue; }
		// [Doruk-Aksoy] Those carried now are in record order, those let go after them.
		const auto at = std::lower_bound(g_riders.begin(), g_riders.begin() + held, list[i].targetRecord, [](const Rider &r, int index) { return r.index < index; });
		size_t n = at - g_riders.begin();
		if (n == held || g_riders[n].index != list[i].targetRecord)
			for (n = held; n < g_riders.size() && g_riders[n].index != list[i].targetRecord; n++) {}
		if (n < g_riders.size()) g_lights.push_back({ i, list[i].x, list[i].y, list[i].z, int(n) });
	}
}

// [Doruk-Aksoy] One carried record's ends put by the view's, as it faces `facing`.
void PoseCarried(Rider &r, const Track &track, uint32_t facing)
{
	uint32_t portalTurn = 0;
	for (const auto &c : g_view.crossings) portalTurn += c.turn;
	const Place to = ComputeCarriedEnd(r.to, g_bodyTo, track.to, ComputeCarriedTurn(r.kind, g_bodyTo.angle, facing, portalTurn));
	// [Doruk-Aksoy] Through a portal its two ends lie on two sides of it, so it is drawn at the far one.
	// [Doruk-Aksoy] And in the tic after, it starts where its end has it by the player.
	const Place from = !g_view.crossings.empty() ? to
		: CopyCrossed() ? ComputeCarriedEnd(r.to, g_bodyTo, track.from, ComputeCarriedTurn(r.kind, g_bodyTo.angle, facing, 0))
		: ComputeCarriedEnd(r.from, g_bodyFrom, track.from, ComputeCarriedTurn(r.kind, r.startFacing, facing, 0));
	r.shift = Between(r.to, to);
	zx::gamecopy::PoseEnds(r.index, r.id, from, to);
}

// [Doruk-Aksoy] The copy's records of the player and what goes with them, their two ends moved to this view's.
void MoveRecords(const Track &track)
{
	const unsigned fill = zx::gamecopy::FillCount();
	const bool still = track.from.x == track.to.x && track.from.y == track.to.y && track.from.z == track.to.z;
	if (fill == g_appliedFill && g_applied == g_view.serial && g_appliedStill == still) return;
	if (fill != g_appliedFill) ListRiders();
	g_appliedFill = fill;
	g_applied = g_view.serial;
	g_appliedStill = still;
	zx::gamecopy::PoseEnds(g_body, g_bodyId, track.from, track.to);
	for (Rider &r : g_riders)
	{
		if (r.released > 0) zx::gamecopy::PoseEnds(r.index, r.id, Shifted(r.from, r.shift, ComputeReleaseShare(r.released - 1)), Shifted(r.to, r.shift, ComputeReleaseShare(r.released)));
		else PoseCarried(r, track, track.to.angle);
	}
	g_turnedTo = track.to.angle;
	const Place bodyShift = Between(g_bodyTo, track.to);
	for (const RiderLight &l : g_lights)
	{
		const Place &by = l.rider < 0 ? bodyShift : g_riders[l.rider].shift;
		const double share = l.rider < 0 ? 1.0 : ComputeReleaseShare(g_riders[l.rider].released);
		zx::gamecopy::MoveLight(l.index, l.x + fixed_t::FromRaw(int64_t(double(by.x) * share)), l.y + fixed_t::FromRaw(int64_t(double(by.y) * share)),
			l.z + fixed_t::FromRaw(int64_t(double(by.z) * share)));
	}
	ZX_COUNT("owneye/riders", "records", g_riders.size());
}

// [Doruk-Aksoy] The player's record in this fill and its ends, false when the copy's view is not from it.
bool FindBody()
{
	const zx::gamecopy::PlayerRecord *const me = zx::gamecopy::Player(consoleplayer);
	if (me == NULL || me->camera != me->mo) return false;
	const zx::gamecopy::ActorRecord *const r = zx::gamecopy::Record(me->mo);
	if (r == NULL) return false;
	if (r->id != g_bodyId || zx::gamecopy::CopyLevel() != g_level) { g_known = false; g_bodyTic = -1; }
	g_bodyId = r->id;
	g_level = zx::gamecopy::CopyLevel();
	g_body = me->mo;
	if (zx::gamecopy::FillCount() == g_appliedFill) return true;
	const int tic = zx::gamecopy::CopyTic();
	if (tic != g_bodyTic) g_lastFacing = g_bodyTic == tic - 1 ? g_bodyTo.angle : r->angle;
	g_bodyTic = tic;
	g_bodyFrom = FromOf(*r);
	g_bodyTo = ToOf(*r);
	g_bodyFrom.viewz = g_bodyTo.viewz = me->viewz.Raw();
	g_bodyFrom.pitch = g_bodyTo.pitch = int32_t(int(r->pitch));
	return true;
}

// [Doruk-Aksoy] The armed tic's eye taken as the view's next end.
void Latch()
{
	Track shown = g_view.track;
	// [Doruk-Aksoy] The last frame showed the copy on its own, and ended where its tic did if that is the one it still holds.
	if (!g_known) shown.to = g_copyShownTic == zx::gamecopy::CopyTic() ? g_bodyTo : g_bodyFrom;
	g_view.track = ComputeTrackStep(shown, g_slot.at, g_slot.jumped || g_jumpNext);
	g_view.crossings.swap(g_slot.crossings);
	g_view.serial++;
	g_view.turnsFrom = g_shownTic = zx::gamecopy::CopyTic() + 1;
	g_jumpNext = false;
	g_known = g_latched = true;
}

// [Doruk-Aksoy] The tic's eye waited for, since the move comes first in a tic and a frame drawn without it would hold the view still.
bool EyeIsReady()
{
	if (g_state.load(std::memory_order_acquire) == kReady) return true;
	const double ms = ComputeEyeWaitMs(g_came);
	if (ms <= 0) return false;
	ZX_ZONE("owneye/wait");
	const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(int64_t(ms * 1000));
	while (g_state.load(std::memory_order_acquire) != kReady)
	{
		if (zx::handoff::GameThreadDone() || std::chrono::steady_clock::now() >= until) return g_state.load(std::memory_order_acquire) == kReady;
		std::this_thread::yield();
	}
	return true;
}

} // namespace

void Arm()
{
	g_state.store(kIdle, std::memory_order_relaxed);
	g_latched = false;
	player_t &me = players[consoleplayer];
	if (!fua_own_eye_early || !playeringame[consoleplayer] || me.mo == NULL || me.camera != me.mo || (me.cheats & CF_CHASECAM) ||
		me.playerstate != PST_LIVE || demoplayback || CLIENTDEMO_IsPlaying() || ComputeHeldOff(g_placed, level.maptime))
		return;
	g_slot.viewer = me.mo->rcSerial;
	g_slot.jumped = false;
	g_slot.crossings.clear();
	g_slot.armedNs = zx::telemetry::NowNs();
	g_state.store(kArmed, std::memory_order_release);
}

void TakeBack()
{
	const int state = g_state.load(std::memory_order_acquire);
	if (state == kReady && !g_latched && FindBody()) Latch();
	// [Doruk-Aksoy] Before the tic's fill, so the copy is still a tic behind it.
	if (state != kIdle && !(g_latched ? g_view.crossings : g_slot.crossings).empty()) g_crossedTic = zx::gamecopy::CopyTic() + 1;
	g_came = state == kReady;
	g_state.store(kIdle, std::memory_order_relaxed);
	if (state == kIdle || g_latched) return;
	// [Doruk-Aksoy] No view took this tic's eye, so what the tic did to the view happens now, as with no early eye.
	if (g_slot.jumped) R_ResetViewInterpolation();
	for (const auto &c : g_slot.crossings) R_AddViewCrossing(g_slot.viewer, c);
}

void Moved(const AActor *pawn)
{
	if (pawn->player == NULL || pawn->player != &players[consoleplayer] || static_cast<const AActor *>(pawn->player->mo) != pawn || CLIENT_PREDICT_IsPredicting())
		return;
	g_movedTic = level.maptime;
	if (!zx::handoff::Deferring() || g_state.load(std::memory_order_acquire) != kArmed || pawn->rcSerial != g_slot.viewer)
		return;
	Place &at = g_slot.at;
	at.x = pawn->x.Raw(); at.y = pawn->y.Raw(); at.z = pawn->z.Raw();
	at.angle = pawn->angle;
	at.viewz = pawn->player->viewz.Raw();
	at.pitch = int32_t(int(pawn->pitch));
	// [Doruk-Aksoy] How long after the handoff the move was made, the least a frame could wait.
	static const zx::telemetry::Counter ready = zx::telemetry::Register(zx::telemetry::CounterSpec{ "owneye/ready", "ms", zx::telemetry::CounterKind::Time, 0 });
	zx::telemetry::Region(ready, g_slot.armedNs, zx::telemetry::NowNs());
	g_state.store(kReady, std::memory_order_release);
}

// [Doruk-Aksoy] Whether the running tic's move is still being made, so what it does to the view goes with its eye.
static bool Keeps()
{
	return zx::handoff::Deferring() && g_state.load(std::memory_order_acquire) == kArmed;
}

bool KeepReset()
{
	if (!Keeps()) return false;
	g_slot.jumped = true;
	g_slot.crossings.clear();
	return true;
}

bool KeepCrossing(unsigned int viewer, const zx::portaltable::PortalViewCrossing &crossing)
{
	if (!Keeps() || viewer != g_slot.viewer) return false;
	g_slot.crossings.push_back(crossing);
	return true;
}

void Placed(const AActor *actor)
{
	const AActor *const me = players[consoleplayer].mo;
	// [Doruk-Aksoy] Counted while the early eye is held off too, or a hold on the player would let go of it every second.
	if (actor != me || g_movedTic != level.maptime) return;
	ComputePlaced(g_placed, level.maptime);
}

void PrepareFrame()
{
	g_use = false;
	if (!FindBody()) { g_known = false; return; }
	const bool armed = zx::handoff::TicInFlight() && g_state.load(std::memory_order_acquire) != kIdle;
	if (armed && !g_latched && EyeIsReady()) Latch();
	if (armed && g_latched)
	{
		g_use = true;
		MoveRecords(g_view.track);
		return;
	}
	if (armed) ZX_COUNT("owneye/late", "frames", 1);
	// [Doruk-Aksoy] The copy's tic was shown a tic ago, so the view stands still at it until the next comes.
	if (g_known && zx::gamecopy::CopyTic() == g_shownTic)
	{
		g_use = true;
		g_view.track = ComputeTrackHeld(g_view.track, g_bodyTo.angle, g_bodyTo.pitch);
		g_view.crossings.clear();
		MoveRecords(g_view.track);
		return;
	}
	g_known = false;
	g_copyShownTic = zx::gamecopy::CopyTic();
}

void TurnRiders(unsigned int facing)
{
	// [Doruk-Aksoy] In the tic of a portal crossing the drawn view turns by the portal too, which the riders' far ends already have.
	if (!g_use || !g_anyTurning || facing == g_turnedTo || !g_view.crossings.empty()) return;
	g_turnedTo = facing;
	for (Rider &r : g_riders)
		if (r.released == 0 && r.kind == kCarriedTurning) PoseCarried(r, g_view.track, facing);
}

void NoteReset()
{
	g_jumpNext = true;
}

const View *ViewFor(int record)
{
	return g_use && record == g_body ? &g_view : NULL;
}

}} // namespace zx::owneye
