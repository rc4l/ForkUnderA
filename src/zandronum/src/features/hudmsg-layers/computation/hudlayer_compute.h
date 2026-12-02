// [Doruk-Aksoy] HudMessage layers: which list a message's type puts it on, and the bits a server's message carries it in.
#pragma once

namespace zx { namespace hudlayers {

// [Doruk-Aksoy] The layers in drawing order's terms, sbar.h's HUDMSGLayer_ values, and the type bits p_acs.h and network.h give them.
enum : int { kLayerOverHud = 0, kLayerUnderHud = 1, kLayerOverMap = 2, kLayerFuaTop = 3, kLayerCount = 4, kLayerDefault = kLayerOverHud };
enum : unsigned { kTypeLayerShift = 12, kTypeLayerMask = 0x0000F000u, kNetLayerShift = 11, kNetLayerMask = 0x00001800u };

// [Doruk-Aksoy] A layer number as a list the status bar has, an unknown one merged into the default as ZDoom always did.
int ComputeHudLayer(int layer);

// [Doruk-Aksoy] The list a HudMessage's type puts it on.
int ComputeHudLayerOfType(unsigned type);

// [Doruk-Aksoy] The bits of a server's message type that carry a HudMessage type's layer.
unsigned ComputeHudNetLayerBits(unsigned type);

// [Doruk-Aksoy] The list a server's message type puts its HudMessage on.
int ComputeHudLayerOfNetType(unsigned netType);

}} // namespace zx::hudlayers
