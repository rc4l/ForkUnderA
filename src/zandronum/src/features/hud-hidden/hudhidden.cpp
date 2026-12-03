#include "features/hud-hidden/hudhidden.h"

#include <atomic>

#include "features/net-session/netrole.h"

namespace zx { namespace hudhidden {

// [Doruk-Aksoy] Set by scripts on the game thread and read by the HUD, which may draw on the main thread.
static std::atomic<int> g_hidden(0);

int SetHidden(int parts)
{
	return g_hidden.exchange(ComputeHiddenParts(parts, !zx::net::IsServer()), std::memory_order_relaxed);
}

bool Hides(int part)
{
	return ComputePartHidden(g_hidden.load(std::memory_order_relaxed), part);
}

void Reset()
{
	g_hidden.store(0, std::memory_order_relaxed);
}

}} // namespace zx::hudhidden
