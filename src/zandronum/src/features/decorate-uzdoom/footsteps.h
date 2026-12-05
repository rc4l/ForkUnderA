#pragma once

struct player_t;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] uzdoom@12d1afcc4e: a MAKEFOOTSTEPS pawn's steps for this tic, sounded and splashed on each machine that hears them and never sent.
void MakeFootsteps(player_t *player);

} }
