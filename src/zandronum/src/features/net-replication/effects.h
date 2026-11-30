// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] net-replication's public header for one-shot effects a server's scripts make, which each client makes itself.

#ifndef ZX_NETREPLICATION_EFFECTS_H
#define ZX_NETREPLICATION_EFFECTS_H

namespace zx { namespace acsparity { struct ParticleSpawn; } }

namespace zx { namespace netreplication {

// [Doruk-Aksoy] A particle a server script spawned: sent to each client whose view is within kParticleSendRange of it, at most kParticlesPerTic a tic each.
void SendParticle(const acsparity::ParticleSpawn &particle);

}} // namespace zx::netreplication

#endif // ZX_NETREPLICATION_EFFECTS_H
